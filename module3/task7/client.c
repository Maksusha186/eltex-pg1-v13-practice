#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include "proto.h"

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static int send_all(int fd, const void *buf, size_t n)
{
    size_t s = 0;
    while (s < n) {
        ssize_t w = send(fd, (const char *)buf + s, n - s, MSG_NOSIGNAL);
        if (w < 0) { if (errno == EINTR) continue; return -1; }
        s += (size_t)w;
    }
    return 0;
}

static int send_frame(int fd, uint8_t type, const void *a, size_t alen, const void *b, size_t blen)
{
    unsigned char h[HDR_LEN];
    uint32_t nl = htonl((uint32_t)(alen + blen));
    h[0] = type;
    memcpy(h + 1, &nl, 4);
    if (send_all(fd, h, HDR_LEN) < 0) return -1;
    if (alen && send_all(fd, a, alen) < 0) return -1;
    if (blen && send_all(fd, b, blen) < 0) return -1;
    return 0;
}

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

static void send_file(int sock, const char *path)
{
    int fd = open(path, O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "Не удалось открыть файл '%s' (%s)\n", path, fd < 0 ? strerror(errno) : "не обычный файл");
        if (fd >= 0) close(fd);
        return;
    }
    const char *bn = base_name(path);
    size_t nlen = strlen(bn) + 1;
    if ((uint64_t)st.st_size + nlen > MAX_FRAME) { fprintf(stderr, "Файл слишком большой (максимум %u МБ)\n", MAX_FRAME >> 20); close(fd); return; }
    unsigned char *data = malloc((size_t)st.st_size + 1);
    size_t got = 0;
    while (got < (size_t)st.st_size) {
        ssize_t r = read(fd, data + got, (size_t)st.st_size - got);
        if (r <= 0) break;
        got += (size_t)r;
    }
    close(fd);
    if (send_frame(sock, C_FILE, bn, nlen, data, got) < 0) fprintf(stderr, "Ошибка отправки файла\n");
    else printf("Файл '%s' (%zu байт) отправлен всем\n", bn, got);
    free(data);
}

static void handle_frame(uint8_t type, unsigned char *p, size_t len)
{
    if (type == S_SYS) printf("%.*s\n", (int)len, p);
    else if (type == S_MSG) {
        unsigned char *z = memchr(p, 0, len);
        if (!z) return;
        printf("[%s]: %.*s\n", p, (int)(len - (size_t)(z - p) - 1), z + 1);
    } else if (type == S_FILE) {
        unsigned char *z1 = memchr(p, 0, len);
        if (!z1) return;
        unsigned char *fn = z1 + 1;
        unsigned char *z2 = memchr(fn, 0, len - (size_t)(fn - p));
        if (!z2) return;
        unsigned char *data = z2 + 1;
        size_t dlen = len - (size_t)(data - p);
        char out[600];
        snprintf(out, sizeof out, "recv_%.60s_%.200s", (char *)p, base_name((char *)fn));
        for (char *q = out; *q; q++) if (*q == '/') *q = '_';
        int fd = open(out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { fprintf(stderr, "Не удалось создать %s: %s\n", out, strerror(errno)); return; }
        size_t w = 0;
        while (w < dlen) {
            ssize_t r = write(fd, data + w, dlen - w);
            if (r < 0) { if (errno == EINTR) continue; break; }
            w += (size_t)r;
        }
        close(fd);
        printf("*** получен файл от %s: %s (%zu байт) -> %s\n", p, fn, dlen, out);
    }
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (argc != 4) { fprintf(stderr, "Использование: %s <адрес> <порт> <имя>\n", argv[0]); return 2; }
    int port = atoi(argv[2]);
    if (port < 1 || port > 65535) { fprintf(stderr, "Некорректный порт\n"); return 2; }

    struct sockaddr_in sa;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, argv[1], &sa.sin_addr) != 1) { fprintf(stderr, "Некорректный адрес %s\n", argv[1]); return 2; }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); return 1; }
    if (connect(sock, (struct sockaddr *)&sa, sizeof sa) < 0) { perror("connect"); return 1; }

    struct sigaction act;
    memset(&act, 0, sizeof act);
    act.sa_handler = on_signal;
    sigemptyset(&act.sa_mask);
    sigaction(SIGINT, &act, NULL);
    signal(SIGPIPE, SIG_IGN);

    send_frame(sock, C_HELLO, argv[3], strlen(argv[3]), NULL, 0);
    printf("Подключено к %s:%d как %s. Команды: /file путь, /quit\n", argv[1], port, argv[3]);

    unsigned char *in = NULL; size_t inlen = 0, incap = 0;
    char line[1024]; size_t linelen = 0;
    int stdin_open = 1, server_alive = 1;

    while (!stop_flag && server_alive) {
        fd_set rs;
        FD_ZERO(&rs);
        FD_SET(sock, &rs);
        if (stdin_open) FD_SET(STDIN_FILENO, &rs);
        if (select(sock + 1, &rs, NULL, NULL, NULL) < 0) { if (errno == EINTR) continue; perror("select"); break; }

        if (FD_ISSET(sock, &rs)) {
            if (inlen + 65536 > incap) {
                incap = incap ? incap * 2 : 131072;
                in = realloc(in, incap);
            }
            ssize_t n = recv(sock, in + inlen, incap - inlen, 0);
            if (n <= 0) { printf("Соединение с сервером закрыто\n"); break; }
            inlen += (size_t)n;
            size_t pos = 0;
            while (inlen - pos >= HDR_LEN) {
                uint32_t len;
                memcpy(&len, in + pos + 1, 4);
                len = ntohl(len);
                if (len > MAX_FRAME) { fprintf(stderr, "Некорректный кадр от сервера\n"); server_alive = 0; break; }
                if (inlen - pos < HDR_LEN + len) {
                    if (incap < pos + HDR_LEN + len + 1) { incap = pos + HDR_LEN + len + 65536; in = realloc(in, incap); }
                    break;
                }
                in[pos + HDR_LEN + len] = 0;
                handle_frame(in[pos], in + pos + HDR_LEN, len);
                pos += HDR_LEN + len;
            }
            if (pos) { memmove(in, in + pos, inlen - pos); inlen -= pos; }
        }
        if (stdin_open && FD_ISSET(STDIN_FILENO, &rs)) {
            char tmp[512];
            ssize_t n = read(STDIN_FILENO, tmp, sizeof tmp);
            if (n <= 0) { stdin_open = 0; break; }
            for (ssize_t i = 0; i < n && !stop_flag; i++) {
                if (tmp[i] != '\n') { if (linelen < sizeof line - 1) line[linelen++] = tmp[i]; continue; }
                line[linelen] = '\0'; linelen = 0;
                if (!line[0]) continue;
                if (!strcmp(line, "/quit")) { stop_flag = 1; break; }
                if (!strncmp(line, "/file ", 6)) send_file(sock, line + 6);
                else if (send_frame(sock, C_MSG, line, strlen(line), NULL, 0) < 0) { fprintf(stderr, "Ошибка отправки\n"); server_alive = 0; }
            }
        }
    }
    send_frame(sock, C_BYE, NULL, 0, NULL, 0);
    shutdown(sock, SHUT_WR);
    close(sock);
    free(in);
    printf("Выход\n");
    return 0;
}

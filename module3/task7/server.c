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
#include <netinet/tcp.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include "proto.h"

struct client {
    int fd;
    char name[64];
    char ip[INET_ADDRSTRLEN];
    unsigned char *in;  size_t inlen, incap;
    unsigned char *out; size_t outlen, outoff, outcap;
    int named;
    struct client *next, *prev;
};

static struct client *head;
static int epfd;
static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static void set_nonblock(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

static void want_out(struct client *c, int on)
{
    struct epoll_event ev;
    ev.events = EPOLLIN | (on ? EPOLLOUT : 0);
    ev.data.ptr = c;
    epoll_ctl(epfd, EPOLL_CTL_MOD, c->fd, &ev);
}

static void queue_frame(struct client *c, uint8_t type, const void *a, size_t alen, const void *b, size_t blen)
{
    size_t plen = alen + blen;
    size_t need = HDR_LEN + plen;
    if (c->outoff > 0 && c->outoff == c->outlen) c->outoff = c->outlen = 0;
    if (c->outlen + need > c->outcap) {
        size_t ncap = c->outcap ? c->outcap : 4096;
        while (ncap < c->outlen + need) ncap *= 2;
        unsigned char *p = realloc(c->out, ncap);
        if (!p) { fprintf(stderr, "нет памяти\n"); return; }
        c->out = p; c->outcap = ncap;
    }
    unsigned char *w = c->out + c->outlen;
    w[0] = type;
    uint32_t nl = htonl((uint32_t)plen);
    memcpy(w + 1, &nl, 4);
    if (alen) memcpy(w + HDR_LEN, a, alen);
    if (blen) memcpy(w + HDR_LEN + alen, b, blen);
    c->outlen += need;
    want_out(c, 1);
}

static void broadcast(struct client *from, uint8_t type, const void *a, size_t alen, const void *b, size_t blen)
{
    for (struct client *c = head; c; c = c->next)
        if (c != from && c->named) queue_frame(c, type, a, alen, b, blen);
}

static void broadcast_sys(struct client *from, const char *fmt, const char *who, const char *ip)
{
    char t[300];
    snprintf(t, sizeof t, fmt, who, ip);
    printf("%s\n", t);
    fflush(stdout);
    broadcast(from, S_SYS, t, strlen(t), NULL, 0);
}

static void remove_client(struct client *c)
{
    if (c->named) broadcast_sys(c, "*** участник %s (%s) не в сети", c->name, c->ip);
    epoll_ctl(epfd, EPOLL_CTL_DEL, c->fd, NULL);
    close(c->fd);
    if (c->prev) c->prev->next = c->next; else head = c->next;
    if (c->next) c->next->prev = c->prev;
    free(c->in); free(c->out); free(c);
}

static int handle_frame(struct client *c, uint8_t type, unsigned char *p, size_t len)
{
    switch (type) {
    case C_HELLO: {
        size_t n = len < sizeof c->name - 1 ? len : sizeof c->name - 1;
        memcpy(c->name, p, n); c->name[n] = '\0';
        for (char *q = c->name; *q; q++) if (*q == '\0' || *q < 32) *q = '_';
        if (!c->name[0]) snprintf(c->name, sizeof c->name, "anon%d", c->fd);
        c->named = 1;
        broadcast_sys(c, "*** в сети появился новый участник: %s (%s)", c->name, c->ip);
        return 1;
    }
    case C_MSG:
        if (!c->named) return 0;
        printf("[%s]: %.*s\n", c->name, (int)len, p);
        fflush(stdout);
        broadcast(c, S_MSG, c->name, strlen(c->name) + 1, p, len);
        return 1;
    case C_FILE: {
        if (!c->named) return 0;
        unsigned char *z = memchr(p, 0, len);
        if (!z) return 0;
        printf("[%s] отправляет файл '%s' (%zu байт) всем\n", c->name, p, len - (size_t)(z - p) - 1);
        fflush(stdout);
        broadcast(c, S_FILE, c->name, strlen(c->name) + 1, p, len);
        return 1;
    }
    case C_BYE:
        return 0;
    default:
        return 0;
    }
}

static int read_client(struct client *c)
{
    for (;;) {
        if (c->inlen + 65536 > c->incap) {
            size_t ncap = c->incap ? c->incap * 2 : 65536;
            while (ncap < c->inlen + 65536) ncap *= 2;
            unsigned char *p = realloc(c->in, ncap);
            if (!p) return 0;
            c->in = p; c->incap = ncap;
        }
        ssize_t n = recv(c->fd, c->in + c->inlen, c->incap - c->inlen, 0);
        if (n == 0) return 0;
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            return 0;
        }
        c->inlen += (size_t)n;
        size_t pos = 0;
        while (c->inlen - pos >= HDR_LEN) {
            uint32_t len;
            memcpy(&len, c->in + pos + 1, 4);
            len = ntohl(len);
            if (len > MAX_FRAME) { fprintf(stderr, "клиент %s: слишком большой кадр\n", c->ip); return 0; }
            if (c->inlen - pos < HDR_LEN + len) {
                if (c->incap < HDR_LEN + len + 65536) {
                    size_t base = pos;
                    memmove(c->in, c->in + base, c->inlen - base);
                    c->inlen -= base; pos = 0;
                    size_t ncap = HDR_LEN + len + 65536;
                    unsigned char *p = realloc(c->in, ncap);
                    if (!p) return 0;
                    c->in = p; c->incap = ncap;
                }
                break;
            }
            uint8_t type = c->in[pos];
            unsigned char saved = c->in[pos + HDR_LEN + len];
            if (pos + HDR_LEN + len < c->incap) c->in[pos + HDR_LEN + len] = 0;
            int ok = handle_frame(c, type, c->in + pos + HDR_LEN, len);
            if (pos + HDR_LEN + len < c->incap) c->in[pos + HDR_LEN + len] = saved;
            if (!ok) return 0;
            pos += HDR_LEN + len;
        }
        if (pos) { memmove(c->in, c->in + pos, c->inlen - pos); c->inlen -= pos; }
    }
    return 1;
}

static int write_client(struct client *c)
{
    while (c->outoff < c->outlen) {
        ssize_t n = send(c->fd, c->out + c->outoff, c->outlen - c->outoff, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return 1;
            if (errno == EINTR) continue;
            return 0;
        }
        c->outoff += (size_t)n;
    }
    c->outoff = c->outlen = 0;
    want_out(c, 0);
    return 1;
}

int main(int argc, char **argv)
{
    int port = argc > 1 ? atoi(argv[1]) : 6000;
    if (port < 1 || port > 65535) { fprintf(stderr, "Использование: %s [порт]\n", argv[0]); return 2; }
    signal(SIGPIPE, SIG_IGN);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    int ls = socket(AF_INET, SOCK_STREAM, 0);
    if (ls < 0) { perror("socket"); return 1; }
    int one = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons((uint16_t)port);
    if (bind(ls, (struct sockaddr *)&a, sizeof a) < 0) { perror("bind"); return 1; }
    if (listen(ls, 16) < 0) { perror("listen"); return 1; }
    set_nonblock(ls);

    epfd = epoll_create1(0);
    struct epoll_event ev = { .events = EPOLLIN, .data.ptr = NULL };
    epoll_ctl(epfd, EPOLL_CTL_ADD, ls, &ev);
    printf("Сервер слушает порт %d (epoll). Остановка: Ctrl+C\n", port);
    fflush(stdout);

    struct epoll_event evs[32];
    while (!stop_flag) {
        int n = epoll_wait(epfd, evs, 32, -1);
        if (n < 0) { if (errno == EINTR) continue; perror("epoll_wait"); break; }
        for (int i = 0; i < n; i++) {
            struct client *c = evs[i].data.ptr;
            if (!c) {
                for (;;) {
                    struct sockaddr_in ca;
                    socklen_t cl = sizeof ca;
                    int fd = accept(ls, (struct sockaddr *)&ca, &cl);
                    if (fd < 0) break;
                    set_nonblock(fd);
                    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
                    struct client *nc = calloc(1, sizeof *nc);
                    nc->fd = fd;
                    inet_ntop(AF_INET, &ca.sin_addr, nc->ip, sizeof nc->ip);
                    nc->next = head;
                    if (head) head->prev = nc;
                    head = nc;
                    struct epoll_event cev = { .events = EPOLLIN, .data.ptr = nc };
                    epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &cev);
                }
                continue;
            }
            int alive = 1;
            if (evs[i].events & (EPOLLERR | EPOLLHUP)) alive = 0;
            if (alive && (evs[i].events & EPOLLIN)) alive = read_client(c);
            if (alive && (evs[i].events & EPOLLOUT)) alive = write_client(c);
            if (!alive) {
                remove_client(c);
                for (int j = i + 1; j < n; j++) if (evs[j].data.ptr == c) evs[j].events = 0;
            }
        }
    }
    while (head) remove_client(head);
    close(ls);
    close(epfd);
    printf("Сервер остановлен\n");
    return 0;
}

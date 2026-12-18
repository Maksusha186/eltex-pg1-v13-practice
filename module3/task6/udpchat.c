#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static int sock;
static struct sockaddr_in bcast;
static unsigned id;
static char name[32];

static void send_pkt(const char *type, const char *text)
{
    char buf[1024];
    int n;
    if (text) n = snprintf(buf, sizeof buf, "%s|%u|%s|%s", type, id, name, text);
    else      n = snprintf(buf, sizeof buf, "%s|%u|%s", type, id, name);
    if (n >= (int)sizeof buf) n = sizeof buf - 1;
    if (sendto(sock, buf, (size_t)n, 0, (struct sockaddr *)&bcast, sizeof bcast) < 0)
        fprintf(stderr, "sendto: %s\n", strerror(errno));
}

static void handle_pkt(char *buf, struct sockaddr_in *from)
{
    char *save = NULL;
    char *type = strtok_r(buf, "|", &save);
    char *sid = strtok_r(NULL, "|", &save);
    char *nick = strtok_r(NULL, "|", &save);
    if (!type || !sid || !nick) return;
    if ((unsigned)strtoul(sid, NULL, 10) == id) return;
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &from->sin_addr, ip, sizeof ip);

    if (strcmp(type, "JOIN") == 0)       printf("*** в сети появился новый участник: %s (%s)\n", nick, ip);
    else if (strcmp(type, "LEAVE") == 0) printf("*** участник %s (%s) не в сети\n", nick, ip);
    else if (strcmp(type, "MSG") == 0) {
        char *text = strtok_r(NULL, "", &save);
        printf("[%s]: %s\n", nick, text ? text : "");
    }
    fflush(stdout);
}

int main(int argc, char **argv)
{
    int port = 5000;
    const char *baddr = "255.255.255.255";
    snprintf(name, sizeof name, "user%d", (int)getpid());

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-n") && i + 1 < argc) snprintf(name, sizeof name, "%s", argv[++i]);
        else if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-b") && i + 1 < argc) baddr = argv[++i];
        else { fprintf(stderr, "Использование: %s [-n имя] [-p порт] [-b bcast_адрес]\n", argv[0]); return 2; }
    }
    if (strchr(name, '|')) { fprintf(stderr, "Имя не должно содержать '|'\n"); return 2; }
    if (port < 1 || port > 65535) { fprintf(stderr, "Некорректный порт\n"); return 2; }

    memset(&bcast, 0, sizeof bcast);
    bcast.sin_family = AF_INET;
    bcast.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, baddr, &bcast.sin_addr) != 1) { fprintf(stderr, "Некорректный адрес %s\n", baddr); return 2; }

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); return 1; }
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, &one, sizeof one);
    if (setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &one, sizeof one) < 0) { perror("SO_BROADCAST"); return 1; }

    struct sockaddr_in local;
    memset(&local, 0, sizeof local);
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons((uint16_t)port);
    if (bind(sock, (struct sockaddr *)&local, sizeof local) < 0) { perror("bind"); return 1; }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    id = ((unsigned)rand() << 16) ^ (unsigned)rand() ^ (unsigned)getpid();

    printf("Вы: %s, порт %d, рассылка на %s. Введите текст; /quit - выход.\n", name, port, baddr);
    send_pkt("JOIN", NULL);

    struct pollfd fds[2] = { { STDIN_FILENO, POLLIN, 0 }, { sock, POLLIN, 0 } };
    int stdin_open = 1;
    while (!stop_flag) {
        fds[0].fd = stdin_open ? STDIN_FILENO : -1;
        if (poll(fds, 2, -1) < 0) { if (errno == EINTR) continue; perror("poll"); break; }

        if (fds[1].revents & POLLIN) {
            char buf[1500];
            struct sockaddr_in from;
            socklen_t fl = sizeof from;
            ssize_t n = recvfrom(sock, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &fl);
            if (n > 0) { buf[n] = '\0'; handle_pkt(buf, &from); }
        }
        if (stdin_open && (fds[0].revents & (POLLIN | POLLHUP))) {
            char line[900];
            if (!fgets(line, sizeof line, stdin)) { stdin_open = 0; break; }
            line[strcspn(line, "\n")] = '\0';
            if (!strcmp(line, "/quit")) break;
            if (line[0]) send_pkt("MSG", line);
        }
    }
    send_pkt("LEAVE", NULL);
    close(sock);
    printf("Вы вышли из чата\n");
    return 0;
}

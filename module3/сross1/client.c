#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include "rawecho_common.h"

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) { fprintf(stderr, "Использование: %s <адрес> <порт> [свой_порт]\n", argv[0]); return 2; }
    struct in_addr srv;
    if (inet_pton(AF_INET, argv[1], &srv) != 1) { fprintf(stderr, "Некорректный адрес\n"); return 2; }
    int sport = atoi(argv[2]);
    if (sport < 1 || sport > 65535) { fprintf(stderr, "Некорректный порт\n"); return 2; }
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    int myport = argc == 4 ? atoi(argv[3]) : 20000 + rand() % 30000;
    if (myport < 1 || myport > 65535) { fprintf(stderr, "Некорректный свой порт\n"); return 2; }

    int s = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (s < 0) { fprintf(stderr, "socket(SOCK_RAW): %s (нужны права root)\n", strerror(errno)); return 1; }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    printf("Клиент, свой UDP-порт %d. Вводите строки; /quit - выход.\n", myport);
    fflush(stdout);

    char line[MAX_PAYLOAD];
    unsigned char buf[65536];
    while (!stop_flag) {
        if (!fgets(line, sizeof line, stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0]) continue;
        if (!strcmp(line, "/quit")) break;
        if (raw_udp_send(s, srv, (uint16_t)myport, (uint16_t)sport, line, strlen(line)) < 0) { perror("sendto"); break; }

        struct timespec t0, now;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        int got = 0;
        while (!got && !stop_flag) {
            clock_gettime(CLOCK_MONOTONIC, &now);
            long left = 2000 - ((now.tv_sec - t0.tv_sec) * 1000 + (now.tv_nsec - t0.tv_nsec) / 1000000);
            if (left <= 0) { printf("(нет ответа от сервера)\n"); break; }
            struct pollfd pf = { s, POLLIN, 0 };
            int pr = poll(&pf, 1, (int)left);
            if (pr < 0) { if (errno == EINTR) continue; break; }
            if (pr == 0) continue;
            ssize_t n = recv(s, buf, sizeof buf, 0);
            struct in_addr src; uint16_t sp, dp; const unsigned char *pl; size_t pn;
            if (n < 0 || raw_udp_parse(buf, (size_t)n, &src, &sp, &dp, &pl, &pn) < 0) continue;
            if (dp != myport || sp != sport || src.s_addr != srv.s_addr) continue;
            printf("Ответ: %.*s\n", (int)pn, pl);
            fflush(stdout);
            got = 1;
        }
    }
    raw_udp_send(s, srv, (uint16_t)myport, (uint16_t)sport, CLOSE_MSG, strlen(CLOSE_MSG));
    printf("Клиент завершен, серверу отправлено уведомление о закрытии\n");
    close(s);
    return 0;
}

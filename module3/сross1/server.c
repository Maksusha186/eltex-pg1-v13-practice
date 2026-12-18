#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include "rawecho_common.h"

#define HASH_SIZE 256

struct entry {
    uint32_t ip; uint16_t port;
    unsigned long counter;
    struct entry *next;
};
static struct entry *table[HASH_SIZE];

static unsigned hash(uint32_t ip, uint16_t port)
{
    uint64_t k = ((uint64_t)ip << 16) | port;
    k *= 0x9E3779B97F4A7C15ull;
    return (unsigned)(k >> 56) % HASH_SIZE;
}

static struct entry *find(uint32_t ip, uint16_t port, int create)
{
    unsigned h = hash(ip, port);
    for (struct entry *e = table[h]; e; e = e->next)
        if (e->ip == ip && e->port == port) return e;
    if (!create) return NULL;
    struct entry *e = calloc(1, sizeof *e);
    e->ip = ip; e->port = port;
    e->next = table[h];
    table[h] = e;
    return e;
}

static int erase(uint32_t ip, uint16_t port)
{
    unsigned h = hash(ip, port);
    for (struct entry **pp = &table[h]; *pp; pp = &(*pp)->next)
        if ((*pp)->ip == ip && (*pp)->port == port) {
            struct entry *e = *pp;
            *pp = e->next;
            free(e);
            return 1;
        }
    return 0;
}

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

int main(int argc, char **argv)
{
    int port = argc > 1 ? atoi(argv[1]) : 7777;
    if (port < 1 || port > 65535) { fprintf(stderr, "Использование: %s [порт]\n", argv[0]); return 2; }

    int s = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (s < 0) { fprintf(stderr, "socket(SOCK_RAW): %s (нужны права root)\n", strerror(errno)); return 1; }
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    printf("Raw-echo сервер, UDP-порт %d\n", port);
    fflush(stdout);

    unsigned char buf[65536];
    while (!stop_flag) {
        ssize_t n = recv(s, buf, sizeof buf, 0);
        if (n < 0) { if (errno == EINTR) continue; perror("recv"); break; }
        struct in_addr src; uint16_t sp, dp; const unsigned char *pl; size_t pn;
        if (raw_udp_parse(buf, (size_t)n, &src, &sp, &dp, &pl, &pn) < 0) continue;
        if (dp != port) continue;

        char msg[MAX_PAYLOAD + 1];
        if (pn > MAX_PAYLOAD) pn = MAX_PAYLOAD;
        memcpy(msg, pl, pn);
        msg[pn] = '\0';
        while (pn && (msg[pn - 1] == '\n' || msg[pn - 1] == '\r')) msg[--pn] = '\0';
        char ipstr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &src, ipstr, sizeof ipstr);

        if (strcmp(msg, CLOSE_MSG) == 0) {
            printf("[%s:%u] закрытие, счетчик %s\n", ipstr, sp, erase(src.s_addr, sp) ? "сброшен" : "не найден");
            fflush(stdout);
            continue;
        }
        struct entry *e = find(src.s_addr, sp, 1);
        e->counter++;
        char reply[MAX_PAYLOAD + 32];
        int rl = snprintf(reply, sizeof reply, "%s %lu", msg, e->counter);
        printf("[%s:%u] '%s' -> '%s'\n", ipstr, sp, msg, reply);
        fflush(stdout);
        raw_udp_send(s, src, (uint16_t)port, sp, reply, (size_t)rl);
    }
    for (int i = 0; i < HASH_SIZE; i++)
        while (table[i]) { struct entry *e = table[i]; table[i] = e->next; free(e); }
    close(s);
    printf("Сервер остановлен\n");
    return 0;
}

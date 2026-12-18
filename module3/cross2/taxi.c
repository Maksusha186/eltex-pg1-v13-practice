#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <sys/timerfd.h>
#include <sys/socket.h>
#include <sys/wait.h>

struct driver {
    pid_t pid;
    int to_fd;
    int from_fd;
    char buf[512];
    size_t blen;
};

static struct driver *drivers;
static size_t ndrivers, capdrivers;

static int write_all(int fd, const char *s)
{
    size_t n = strlen(s), w = 0;
    while (w < n) {
        ssize_t r = write(fd, s + w, n - w);
        if (r < 0) { if (errno == EINTR) continue; return -1; }
        w += (size_t)r;
    }
    return 0;
}

static int driver_main(int cmd_fd, int rsp_fd)
{
    int tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
    if (tfd < 0) return 1;
    int busy = 0;
    char buf[256]; size_t blen = 0;

    for (;;) {
        struct pollfd pf[2] = { { cmd_fd, POLLIN, 0 }, { tfd, POLLIN, 0 } };
        if (poll(pf, 2, -1) < 0) { if (errno == EINTR) continue; return 1; }

        if (pf[1].revents & POLLIN) {
            uint64_t exp;
            if (read(tfd, &exp, sizeof exp) > 0 && busy) {
                busy = 0;
                write_all(rsp_fd, "DONE\n");
            }
        }
        if (pf[0].revents & (POLLIN | POLLHUP)) {
            ssize_t n = read(cmd_fd, buf + blen, sizeof buf - blen - 1);
            if (n <= 0) return 0;
            blen += (size_t)n;
            char *nl;
            buf[blen] = '\0';
            while ((nl = memchr(buf, '\n', blen))) {
                *nl = '\0';
                char out[128];
                struct itimerspec cur;
                timerfd_gettime(tfd, &cur);
                long left = (long)cur.it_value.tv_sec + (cur.it_value.tv_nsec > 0 ? 1 : 0);
                if (busy && left <= 0) left = 1;

                if (strncmp(buf, "TASK ", 5) == 0) {
                    int sec = atoi(buf + 5);
                    if (busy) { snprintf(out, sizeof out, "Busy %ld\n", left); }
                    else if (sec <= 0) { snprintf(out, sizeof out, "Error: некорректное время\n"); }
                    else {
                        struct itimerspec its = { .it_value = { .tv_sec = sec } };
                        timerfd_settime(tfd, 0, &its, NULL);
                        busy = 1;
                        snprintf(out, sizeof out, "OK задача принята на %d сек\n", sec);
                    }
                } else if (strcmp(buf, "STATUS") == 0) {
                    if (busy) snprintf(out, sizeof out, "Busy %ld\n", left);
                    else snprintf(out, sizeof out, "Available\n");
                } else snprintf(out, sizeof out, "Error: неизвестная команда\n");
                write_all(rsp_fd, out);

                size_t rest = blen - (size_t)(nl - buf) - 1;
                memmove(buf, nl + 1, rest);
                blen = rest;
                buf[blen] = '\0';
            }
        }
    }
}

static int create_driver(void)
{
    int c2d[2];
#ifndef IPC_SOCKETPAIR
    int d2c[2];
#endif
#ifdef IPC_SOCKETPAIR
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, c2d) < 0) { perror("socketpair"); return -1; }
    int p_to = c2d[0], p_from = c2d[0], d_cmd = c2d[1], d_rsp = c2d[1];
#else
    if (pipe(c2d) < 0 || pipe(d2c) < 0) { perror("pipe"); return -1; }
    int p_to = c2d[1], p_from = d2c[0], d_cmd = c2d[0], d_rsp = d2c[1];
#endif
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return -1; }
    if (pid == 0) {
        for (size_t i = 0; i < ndrivers; i++) { close(drivers[i].to_fd); if (drivers[i].from_fd != drivers[i].to_fd) close(drivers[i].from_fd); }
#ifndef IPC_SOCKETPAIR
        close(p_to); close(p_from);
#else
        close(p_to);
#endif
        signal(SIGINT, SIG_DFL);
        int rc = driver_main(d_cmd, d_rsp);
        _exit(rc);
    }
#ifndef IPC_SOCKETPAIR
    close(d_cmd); close(d_rsp);
#else
    close(d_cmd);
#endif
    if (ndrivers == capdrivers) {
        capdrivers = capdrivers ? capdrivers * 2 : 8;
        drivers = realloc(drivers, capdrivers * sizeof *drivers);
    }
    drivers[ndrivers] = (struct driver){ .pid = pid, .to_fd = p_to, .from_fd = p_from };
    ndrivers++;
    return (int)pid;
}

static struct driver *find_driver(pid_t pid)
{
    for (size_t i = 0; i < ndrivers; i++) if (drivers[i].pid == pid) return &drivers[i];
    return NULL;
}

static void ask(struct driver *d, const char *cmd)
{
    if (write_all(d->to_fd, cmd) < 0) printf("driver %d недоступен: %s\n", (int)d->pid, strerror(errno));
}

static void handle_cli(char *line)
{
    char cmd[64] = "";
    long a = 0, b = 0;
    int n = sscanf(line, "%63s %ld %ld", cmd, &a, &b);
    if (n <= 0) return;

    if (!strcmp(cmd, "create_driver")) {
        int pid = create_driver();
        if (pid > 0) printf("driver создан, pid=%d\n", pid);
    } else if (!strcmp(cmd, "send_task")) {
        if (n != 3 || b <= 0) { printf("Использование: send_task <pid> <task_timer>\n"); return; }
        struct driver *d = find_driver((pid_t)a);
        if (!d) { printf("driver с pid %ld не найден\n", a); return; }
        char out[64];
        snprintf(out, sizeof out, "TASK %ld\n", b);
        ask(d, out);
    } else if (!strcmp(cmd, "get_status")) {
        if (n != 2) { printf("Использование: get_status <pid>\n"); return; }
        struct driver *d = find_driver((pid_t)a);
        if (!d) { printf("driver с pid %ld не найден\n", a); return; }
        ask(d, "STATUS\n");
    } else if (!strcmp(cmd, "get_drivers")) {
        if (!ndrivers) printf("drivers нет\n");
        for (size_t i = 0; i < ndrivers; i++) ask(&drivers[i], "STATUS\n");
    } else if (!strcmp(cmd, "help")) {
        printf("create_driver | send_task <pid> <task_timer> | get_status <pid> | get_drivers | quit\n");
    } else printf("неизвестная команда '%s' (help - список)\n", cmd);
}

static void handle_response(struct driver *d, char *line)
{
    if (!strcmp(line, "DONE")) printf("[driver %d] задание выполнено, статус: Available\n", (int)d->pid);
    else printf("[driver %d] %s\n", (int)d->pid, line);
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    printf("Опорный пункт такси. Команды: create_driver, send_task <pid> <сек>, get_status <pid>, get_drivers, quit\n");
    char in[512]; size_t inlen = 0;
    int stdin_open = 1;

    for (;;) {
        size_t nf = ndrivers + 1;
        struct pollfd *pf = malloc(nf * sizeof *pf);
        pf[0] = (struct pollfd){ stdin_open ? STDIN_FILENO : -1, POLLIN, 0 };
        for (size_t i = 0; i < ndrivers; i++) pf[i + 1] = (struct pollfd){ drivers[i].from_fd, POLLIN, 0 };
        if (poll(pf, nf, -1) < 0) { free(pf); if (errno == EINTR) continue; perror("poll"); break; }

        int quit = 0;
        if (pf[0].revents & (POLLIN | POLLHUP)) {
            ssize_t n = read(STDIN_FILENO, in + inlen, sizeof in - inlen - 1);
            if (n <= 0) { stdin_open = 0; quit = 1; }
            else {
                inlen += (size_t)n;
                in[inlen] = '\0';
                char *nl;
                while ((nl = memchr(in, '\n', inlen))) {
                    *nl = '\0';
                    if (!strcmp(in, "quit") || !strcmp(in, "exit")) quit = 1;
                    else handle_cli(in);
                    size_t rest = inlen - (size_t)(nl - in) - 1;
                    memmove(in, nl + 1, rest);
                    inlen = rest;
                    in[inlen] = '\0';
                    if (quit) break;
                }
                if (inlen >= sizeof in - 1) inlen = 0;
            }
        }
        for (size_t i = 0; i < ndrivers; i++) {
            if (!(pf[i + 1].revents & (POLLIN | POLLHUP))) continue;
            struct driver *d = &drivers[i];
            ssize_t n = read(d->from_fd, d->buf + d->blen, sizeof d->buf - d->blen - 1);
            if (n <= 0) {
                printf("[driver %d] завершил работу\n", (int)d->pid);
                close(d->to_fd);
                if (d->from_fd != d->to_fd) close(d->from_fd);
                waitpid(d->pid, NULL, 0);
                drivers[i] = drivers[--ndrivers];
                break;
            }
            d->blen += (size_t)n;
            d->buf[d->blen] = '\0';
            char *nl;
            while ((nl = memchr(d->buf, '\n', d->blen))) {
                *nl = '\0';
                handle_response(d, d->buf);
                size_t rest = d->blen - (size_t)(nl - d->buf) - 1;
                memmove(d->buf, nl + 1, rest);
                d->blen = rest;
                d->buf[d->blen] = '\0';
            }
        }
        free(pf);
        fflush(stdout);
        if (quit) break;
    }

    for (size_t i = 0; i < ndrivers; i++) {
        close(drivers[i].to_fd);
        if (drivers[i].from_fd != drivers[i].to_fd) close(drivers[i].from_fd);
    }
    for (size_t i = 0; i < ndrivers; i++) waitpid(drivers[i].pid, NULL, 0);
    free(drivers);
    printf("Опорный пункт завершен\n");
    return 0;
}

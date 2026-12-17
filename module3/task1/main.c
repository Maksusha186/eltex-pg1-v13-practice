
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define BLOCK 4096

enum { MSG_READY = 1, MSG_FILE, MSG_END, MSG_ACK, MSG_ERR };

struct msg {
    uint32_t type;
    uint64_t size;
    char     name[256];
};

static int read_full(int fd, void *buf, size_t n)
{
    size_t got = 0;
    while (got < n) {
        ssize_t r = read(fd, (char *)buf + got, n - got);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return got == 0 ? 0 : -1;
        got += (size_t)r;
    }
    return 1;
}

static int write_full(int fd, const void *buf, size_t n)
{
    size_t sent = 0;
    while (sent < n) {
        ssize_t w = write(fd, (const char *)buf + sent, n - sent);
        if (w < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        sent += (size_t)w;
    }
    return 0;
}

static int send_msg(int fd, uint32_t type, const char *name, uint64_t size)
{
    struct msg m;
    memset(&m, 0, sizeof m);
    m.type = type;
    m.size = size;
    if (name) strncpy(m.name, name, sizeof m.name - 1);
    return write_full(fd, &m, sizeof m);
}

static int child_main(int in_fd, int out_fd)
{
    struct msg m;
    char buf[BLOCK];
    int rc = 0;

    if (send_msg(out_fd, MSG_READY, NULL, 0) < 0) return 1;

    for (;;) {
        int r = read_full(in_fd, &m, sizeof m);
        if (r <= 0) {
            fprintf(stderr, "[child] канал закрыт без сообщения о завершении\n");
            rc = 1;
            break;
        }
        if (m.type == MSG_END) {
            printf("[child] получено уведомление о завершении\n");
            break;
        }
        if (m.type != MSG_FILE) {
            fprintf(stderr, "[child] неожиданное сообщение типа %u\n", m.type);
            rc = 1;
            break;
        }

        char outname[300];
        snprintf(outname, sizeof outname, "%.255s.copy", m.name);
        int ofd = open(outname, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int failed = 0;
        if (ofd < 0) {
            fprintf(stderr, "[child] не удалось создать %s: %s\n", outname, strerror(errno));
            failed = 1;
        }

        uint64_t left = m.size;
        while (left > 0) {
            size_t want = left < BLOCK ? (size_t)left : BLOCK;
            if (read_full(in_fd, buf, want) != 1) {
                fprintf(stderr, "[child] обрыв канала при приеме %s\n", m.name);
                if (ofd >= 0) close(ofd);
                return 1;
            }
            if (!failed && write_full(ofd, buf, want) < 0) {
                fprintf(stderr, "[child] ошибка записи %s: %s\n", outname, strerror(errno));
                failed = 1;
            }
            left -= want;
        }
        if (ofd >= 0) close(ofd);

        if (!failed)
            printf("[child] файл %s сохранен (%llu байт)\n", outname, (unsigned long long)m.size);
        if (send_msg(out_fd, failed ? MSG_ERR : MSG_ACK, m.name, m.size) < 0) return 1;
    }
    return rc;
}

static int send_file(int to_fd, int from_fd, const char *path)
{
    struct stat st;
    char buf[BLOCK];
    struct msg reply;

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "Ошибка: файл '%s' недоступен: %s\n", path, strerror(errno));
        return 0;
    }
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "Ошибка: '%s' не является обычным файлом\n", path);
        close(fd);
        return 0;
    }
    if (strlen(path) > 250) {
        fprintf(stderr, "Ошибка: слишком длинное имя файла '%.40s...'\n", path);
        close(fd);
        return 0;
    }

    if (send_msg(to_fd, MSG_FILE, path, (uint64_t)st.st_size) < 0) { close(fd); return -1; }

    uint64_t left = (uint64_t)st.st_size;
    while (left > 0) {
        size_t want = left < BLOCK ? (size_t)left : BLOCK;
        ssize_t r = read(fd, buf, want);
        if (r < 0) {
            if (errno == EINTR) continue;
            perror("read");
            r = 0;
        }
        if (r == 0) {
            fprintf(stderr, "Предупреждение: файл '%s' изменился во время передачи\n", path);
            memset(buf, 0, want);
            r = (ssize_t)want;
        }
        if (write_full(to_fd, buf, (size_t)r) < 0) { close(fd); return -1; }
        left -= (uint64_t)r;
    }
    close(fd);

    if (read_full(from_fd, &reply, sizeof reply) != 1) {
        fprintf(stderr, "[parent] нет подтверждения от дочернего процесса\n");
        return -1;
    }
    if (reply.type == MSG_ACK) printf("[parent] %s передан\n", path);
    else fprintf(stderr, "[parent] дочерний процесс не смог сохранить %s\n", path);
    return 0;
}

int main(int argc, char **argv)
{
    const char *pname = NULL;
    int first = 1;
    int nfiles;

    while (first < argc && argv[first][0] == '-' && argv[first][1]) {
        if (strcmp(argv[first], "-p") == 0) {
            if (first + 1 >= argc) {
                fprintf(stderr, "Ошибка: у ключа -p не указано имя канала\n");
                return 2;
            }
            pname = argv[first + 1];
            first += 2;
        } else if (strcmp(argv[first], "--") == 0) {
            first++;
            break;
        } else {
            fprintf(stderr, "Ошибка: неизвестный ключ %s\n", argv[first]);
            return 2;
        }
    }
    nfiles = argc - first;
    if (nfiles <= 0) {
        fprintf(stderr, "Использование: %s [-p имя_канала] файл1 [файл2 ...]\n", argv[0]);
        return 2;
    }

    signal(SIGPIPE, SIG_IGN);

    int p2c[2] = {-1, -1}, c2p[2] = {-1, -1};
    char fifo_fwd[512], fifo_back[520];

    if (pname) {
        snprintf(fifo_fwd, sizeof fifo_fwd, "%s", pname);
        snprintf(fifo_back, sizeof fifo_back, "%s.back", pname);
        if (mkfifo(fifo_fwd, 0600) < 0) {
            fprintf(stderr, "Ошибка: mkfifo(%s): %s\n", fifo_fwd, strerror(errno));
            return 1;
        }
        if (mkfifo(fifo_back, 0600) < 0) {
            fprintf(stderr, "Ошибка: mkfifo(%s): %s\n", fifo_back, strerror(errno));
            unlink(fifo_fwd);
            return 1;
        }
    } else {
        if (pipe(p2c) < 0 || pipe(c2p) < 0) { perror("pipe"); return 1; }
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        if (pname) { unlink(fifo_fwd); unlink(fifo_back); }
        return 1;
    }

    if (pid == 0) {
        int in_fd, out_fd;
        if (pname) {
            in_fd = open(fifo_fwd, O_RDONLY);
            out_fd = open(fifo_back, O_WRONLY);
            if (in_fd < 0 || out_fd < 0) { perror("[child] open fifo"); _exit(1); }
        } else {
            close(p2c[1]);
            close(c2p[0]);
            in_fd = p2c[0];
            out_fd = c2p[1];
        }
        int rc = child_main(in_fd, out_fd);
        close(in_fd);
        close(out_fd);
        _exit(rc);
    }

    int to_fd, from_fd;
    if (pname) {
        to_fd = open(fifo_fwd, O_WRONLY);
        from_fd = open(fifo_back, O_RDONLY);
        if (to_fd < 0 || from_fd < 0) { perror("[parent] open fifo"); kill(pid, SIGTERM); waitpid(pid, NULL, 0); unlink(fifo_fwd); unlink(fifo_back); return 1; }
    } else {
        close(p2c[0]);
        close(c2p[1]);
        to_fd = p2c[1];
        from_fd = c2p[0];
    }

    int rc = 0;
    struct msg ready;
    if (read_full(from_fd, &ready, sizeof ready) != 1 || ready.type != MSG_READY) {
        fprintf(stderr, "[parent] дочерний процесс не сообщил о готовности\n");
        rc = 1;
    } else {
        printf("[parent] дочерний процесс готов, канал: %s\n", pname ? pname : "неименованный (pipe)");
        for (int i = first; i < argc; i++) {
            if (send_file(to_fd, from_fd, argv[i]) < 0) { rc = 1; break; }
        }
        if (rc == 0) send_msg(to_fd, MSG_END, NULL, 0);
    }

    close(to_fd);
    close(from_fd);
    int status = 0;
    waitpid(pid, &status, 0);
    if (pname) { unlink(fifo_fwd); unlink(fifo_back); }
    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) rc = 1;
    return rc;
}
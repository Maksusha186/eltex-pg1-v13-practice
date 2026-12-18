
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <mqueue.h>
#include <sys/stat.h>

#define PRIO_MSG 1
#define PRIO_END 30
#define MSG_SIZE 256
#define MAX_MSGS 10

static volatile sig_atomic_t got_sigint = 0;
static void on_sigint(int s) { (void)s; got_sigint = 1; }

static int send_msg(mqd_t q, const char *text, unsigned prio)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 2;
    if (mq_timedsend(q, text, strlen(text) + 1, prio, &ts) < 0) {
        fprintf(stderr, "Не удалось отправить сообщение: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2 || strchr(argv[1], '/') || !argv[1][0] || strlen(argv[1]) > 200) {
        fprintf(stderr, "Использование: %s <имя_очереди> (без символа '/')\n", argv[0]);
        return 2;
    }
    char n1[256], n2[256];
    snprintf(n1, sizeof n1, "/%s_1", argv[1]);
    snprintf(n2, sizeof n2, "/%s_2", argv[1]);

    struct mq_attr attr;
    memset(&attr, 0, sizeof attr);
    attr.mq_maxmsg = MAX_MSGS;
    attr.mq_msgsize = MSG_SIZE;

    mqd_t rq, sq;
    int creator = 0;

    mqd_t q1 = mq_open(n1, O_CREAT | O_EXCL | O_RDWR | O_NONBLOCK, 0600, &attr);
    if (q1 != (mqd_t)-1) {
        creator = 1;
        mqd_t q2 = mq_open(n2, O_CREAT | O_RDWR | O_NONBLOCK, 0600, &attr);
        if (q2 == (mqd_t)-1) { perror("mq_open(_2)"); mq_close(q1); mq_unlink(n1); return 1; }
        rq = q1;
        sq = q2;
        printf("Очереди %s и %s созданы. Жду собеседника...\n", n1, n2);
    } else if (errno == EEXIST) {
        sq = mq_open(n1, O_WRONLY | O_NONBLOCK);
        if (sq == (mqd_t)-1) { perror("mq_open(_1)"); return 1; }
        rq = (mqd_t)-1;
        for (int i = 0; i < 20; i++) {
            rq = mq_open(n2, O_RDONLY | O_NONBLOCK);
            if (rq != (mqd_t)-1 || errno != ENOENT) break;
            usleep(100000);
        }
        if (rq == (mqd_t)-1) { perror("mq_open(_2)"); return 1; }
        printf("Подключился к существующим очередям. Можно писать.\n");
    } else {
        perror("mq_open(_1)");
        return 1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sigint;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    struct mq_attr ra;
    mq_getattr(rq, &ra);
    size_t rbuf_size = (size_t)ra.mq_msgsize;
    char *rbuf = malloc(rbuf_size + 1);

    printf("Вводите сообщения; /quit или Ctrl+D - выход.\n");
    struct pollfd fds[2] = { { .fd = STDIN_FILENO, .events = POLLIN }, { .fd = (int)rq, .events = POLLIN } };
    int peer_left = 0, stdin_open = 1;

    for (;;) {
        if (got_sigint) { printf("\nSIGINT: уведомляю собеседника и выхожу\n"); break; }
        fds[0].fd = stdin_open ? STDIN_FILENO : -1;
        int pr = poll(fds, 2, -1);
        if (pr < 0) { if (errno == EINTR) continue; perror("poll"); break; }

        if (fds[1].revents & POLLIN) {
            unsigned prio;
            ssize_t n;
            while ((n = mq_receive(rq, rbuf, rbuf_size, &prio)) >= 0) {
                rbuf[n < (ssize_t)rbuf_size ? n : (ssize_t)rbuf_size - 1] = '\0';
                if (prio == PRIO_END) { printf("*** собеседник завершил работу ***\n"); peer_left = 1; break; }
                printf("<< %s\n", rbuf);
            }
            if (peer_left) break;
        }
        if (stdin_open && (fds[0].revents & (POLLIN | POLLHUP))) {
            char line[MSG_SIZE];
            if (!fgets(line, sizeof line, stdin)) { break; }
            line[strcspn(line, "\n")] = '\0';
            if (strcmp(line, "/quit") == 0) break;
            if (line[0]) send_msg(sq, line, PRIO_MSG);
        }
    }

    if (!peer_left) send_msg(sq, "bye", PRIO_END);

    mq_close(rq);
    mq_close(sq);
    if (creator) {
        mq_unlink(n1);
        mq_unlink(n2);
        printf("Очереди удалены\n");
    }
    free(rbuf);
    return 0;
}

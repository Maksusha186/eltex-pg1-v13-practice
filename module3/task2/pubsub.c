
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

#define QKEY       0x20260317
#define TEXT_LEN   1024
#define TOPIC_LEN  64
#define SHUTDOWN_TIMEOUT 5

struct qmsg {
    long mtype;
    char text[TEXT_LEN];
};

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static void install_handlers(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static int send_text(int qid, long type, int nowait, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
#include <stdarg.h>
static int send_text(int qid, long type, int nowait, const char *fmt, ...)
{
    struct qmsg m;
    va_list ap;
    m.mtype = type;
    va_start(ap, fmt);
    vsnprintf(m.text, TEXT_LEN, fmt, ap);
    va_end(ap);
    return msgsnd(qid, &m, strlen(m.text) + 1, nowait ? IPC_NOWAIT : 0);
}

struct sub { pid_t pid; char topic[TOPIC_LEN]; };

static struct sub *subs; static size_t nsubs, capsubs;
static pid_t *pubs;      static size_t npubs, cappubs;

static void add_sub(pid_t pid, const char *topic)
{
    for (size_t i = 0; i < nsubs; i++)
        if (subs[i].pid == pid && strcmp(subs[i].topic, topic) == 0) return;
    if (nsubs == capsubs) {
        capsubs = capsubs ? capsubs * 2 : 16;
        subs = realloc(subs, capsubs * sizeof *subs);
        if (!subs) { perror("realloc"); exit(1); }
    }
    subs[nsubs].pid = pid;
    snprintf(subs[nsubs].topic, TOPIC_LEN, "%s", topic);
    nsubs++;
    printf("[broker] подписчик %d подписался на '%s'\n", (int)pid, topic);
}

static void del_sub(pid_t pid, const char *topic)
{
    for (size_t i = 0; i < nsubs; i++)
        if (subs[i].pid == pid && strcmp(subs[i].topic, topic) == 0) {
            subs[i] = subs[--nsubs];
            printf("[broker] подписчик %d отписался от '%s'\n", (int)pid, topic);
            return;
        }
}

static void del_sub_all(pid_t pid)
{
    for (size_t i = 0; i < nsubs; ) {
        if (subs[i].pid == pid) subs[i] = subs[--nsubs];
        else i++;
    }
}

static void add_pub(pid_t pid)
{
    for (size_t i = 0; i < npubs; i++) if (pubs[i] == pid) return;
    if (npubs == cappubs) {
        cappubs = cappubs ? cappubs * 2 : 16;
        pubs = realloc(pubs, cappubs * sizeof *pubs);
        if (!pubs) { perror("realloc"); exit(1); }
    }
    pubs[npubs++] = pid;
}

static void broker_handle(int qid, char *text)
{
    char *payload = strchr(text, '\n');
    if (payload) *payload++ = '\0'; else payload = "";

    char *save = NULL;
    char *cmd = strtok_r(text, ",", &save);
    char *spid = strtok_r(NULL, ",", &save);
    char *topic = strtok_r(NULL, "", &save);
    if (!cmd || !spid || !topic) { fprintf(stderr, "[broker] некорректное сообщение\n"); return; }
    pid_t pid = (pid_t)atoi(spid);
    if (pid <= 1) { fprintf(stderr, "[broker] некорректный pid\n"); return; }

    if (strcmp(cmd, "subscribe") == 0) add_sub(pid, topic);
    else if (strcmp(cmd, "unsubscribe") == 0) del_sub(pid, topic);
    else if (strcmp(cmd, "register") == 0) { add_pub(pid); printf("[broker] издатель %d (тема '%s')\n", (int)pid, topic); }
    else if (strcmp(cmd, "send") == 0) {
        add_pub(pid);
        int delivered = 0;
        for (size_t i = 0; i < nsubs; ) {
            if (strcmp(subs[i].topic, topic) != 0) { i++; continue; }
            if (kill(subs[i].pid, 0) < 0 && errno == ESRCH) {
                printf("[broker] подписчик %d не существует, удален\n", (int)subs[i].pid);
                del_sub_all(subs[i].pid);
                i = 0;
                continue;
            }
            if (send_text(qid, subs[i].pid, 1, "[%s] от издателя %d: %s", topic, (int)pid, payload) == 0)
                delivered++;
            else if (errno != EAGAIN) { perror("[broker] msgsnd"); }
            i++;
        }
        printf("[broker] '%s' от %d: '%s' -> получателей: %d\n", topic, (int)pid, payload, delivered);
    } else fprintf(stderr, "[broker] неизвестная команда '%s'\n", cmd);
}

static int broker(void)
{
    int qid = msgget(QKEY, IPC_CREAT | IPC_EXCL | 0666);
    if (qid < 0) {
        if (errno == EEXIST) fprintf(stderr, "Брокер уже запущен (очередь сообщений существует). Завершаюсь.\n");
        else perror("msgget");
        return 1;
    }
    install_handlers();
    printf("[broker] очередь создана, id=%d, pid=%d. Остановка: Ctrl+C\n", qid, (int)getpid());

    struct qmsg m;
    while (!stop_flag) {
        ssize_t n = msgrcv(qid, &m, TEXT_LEN, 1, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("[broker] msgrcv");
            break;
        }
        m.text[n < TEXT_LEN ? n : TEXT_LEN - 1] = '\0';
        broker_handle(qid, m.text);
    }

    printf("[broker] завершение работы, рассылаю SIGINT участникам\n");
    for (size_t i = 0; i < npubs; i++) kill(pubs[i], SIGINT);
    for (size_t i = 0; i < nsubs; i++) {
        int dup = 0;
        for (size_t j = 0; j < i; j++) if (subs[j].pid == subs[i].pid) dup = 1;
        if (!dup) kill(subs[i].pid, SIGINT);
    }
    struct msqid_ds ds;
    for (int t = 0; t < SHUTDOWN_TIMEOUT * 10; t++) {
        while (msgrcv(qid, &m, TEXT_LEN, 1, IPC_NOWAIT) >= 0) { }
        if (msgctl(qid, IPC_STAT, &ds) == 0 && ds.msg_qnum == 0) break;
        usleep(100000);
    }
    msgctl(qid, IPC_RMID, NULL);
    printf("[broker] очередь удалена\n");
    free(subs); free(pubs);
    return 0;
}

static int publisher(const char *topic, int count, double delay)
{
    int qid = msgget(QKEY, 0);
    if (qid < 0) { fprintf(stderr, "Брокер не запущен (очередь недоступна)\n"); return 1; }
    install_handlers();
    pid_t me = getpid();

    if (send_text(qid, 1, 0, "register,%d,%s", (int)me, topic) < 0) { perror("msgsnd"); return 1; }
    printf("[pub %d] тема '%s'\n", (int)me, topic);

    char line[512];
    int i = 0;
    while (!stop_flag) {
        if (count > 0) {
            if (i >= count) break;
            snprintf(line, sizeof line, "сообщение #%d", ++i);
        } else {
            if (!fgets(line, sizeof line, stdin)) break;
            line[strcspn(line, "\n")] = '\0';
            if (!line[0]) continue;
        }
        if (send_text(qid, 1, 0, "send,%d,%s\n%s", (int)me, topic, line) < 0) {
            if (errno == EINTR) continue;
            fprintf(stderr, "[pub %d] очередь недоступна: %s\n", (int)me, strerror(errno));
            return 1;
        }
        printf("[pub %d] отправлено: %s\n", (int)me, line);
        if (count > 0 && delay > 0) {
            struct timespec ts = { (time_t)delay, (long)((delay - (long)delay) * 1e9) };
            nanosleep(&ts, NULL);
        }
    }
    printf("[pub %d] завершение%s\n", (int)me, stop_flag ? " (получен сигнал)" : "");
    return 0;
}

static int subscriber(char **topics, int ntopics)
{
    int qid = msgget(QKEY, 0);
    if (qid < 0) { fprintf(stderr, "Брокер не запущен (очередь недоступна)\n"); return 1; }
    install_handlers();
    pid_t me = getpid();

    for (int i = 0; i < ntopics; i++)
        if (send_text(qid, 1, 0, "subscribe,%d,%s", (int)me, topics[i]) < 0) { perror("msgsnd"); return 1; }
    printf("[sub %d] подписан на %d тем(ы), жду сообщения\n", (int)me, ntopics);

    struct qmsg m;
    int queue_gone = 0;
    while (!stop_flag) {
        ssize_t n = msgrcv(qid, &m, TEXT_LEN, (long)me, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EIDRM || errno == EINVAL) { queue_gone = 1; break; }
            perror("[sub] msgrcv");
            break;
        }
        m.text[n < TEXT_LEN ? n : TEXT_LEN - 1] = '\0';
        printf("[sub %d] получено: %s\n", (int)me, m.text);
        fflush(stdout);
    }
    if (!queue_gone) {
        for (int i = 0; i < ntopics; i++)
            send_text(qid, 1, 1, "unsubscribe,%d,%s", (int)me, topics[i]);
    }
    printf("[sub %d] завершение (%s)\n", (int)me, queue_gone ? "очередь недоступна" : "получен сигнал");
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc >= 2 && strcmp(argv[1], "-b") == 0) return broker();

    if (argc >= 3 && strcmp(argv[1], "-p") == 0) {
        int count = 0; double delay = 0;
        for (int i = 3; i + 1 < argc; i += 2) {
            if (strcmp(argv[i], "-n") == 0) count = atoi(argv[i + 1]);
            else if (strcmp(argv[i], "-d") == 0) delay = atof(argv[i + 1]);
        }
        if (strchr(argv[2], ',') || strlen(argv[2]) >= TOPIC_LEN) { fprintf(stderr, "Недопустимая тема\n"); return 2; }
        return publisher(argv[2], count, delay);
    }
    if (argc >= 3 && strcmp(argv[1], "-s") == 0) {
        for (int i = 2; i < argc; i++)
            if (strchr(argv[i], ',') || strlen(argv[i]) >= TOPIC_LEN) { fprintf(stderr, "Недопустимая тема '%s'\n", argv[i]); return 2; }
        return subscriber(argv + 2, argc - 2);
    }
    fprintf(stderr, "Использование:\n  %s -b\n  %s -p <тема> [-n N] [-d сек]\n  %s -s <тема1> [тема2 ...]\n", argv[0], argv[0], argv[0]);
    return 2;
}

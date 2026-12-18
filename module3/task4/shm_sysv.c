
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
#include <sys/shm.h>
#include <sys/sem.h>

#define SHM_KEY  0x20260401
#define SEM_KEY  0x20260402
#define SHM_SIZE 4096
#define MAX_PER_BLOCK 20

struct header { int ready; int first; };
struct block  { int count; int next; int data[]; };

union semun { int val; struct semid_ds *buf; unsigned short *array; };

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static int sem_lock(int sid)
{
    struct sembuf op = { 0, -1, SEM_UNDO };
    while (semop(sid, &op, 1) < 0) {
        if (errno == EINTR) { if (stop_flag) return -1; continue; }
        return -1;
    }
    return 0;
}
static void sem_unlock(int sid)
{
    struct sembuf op = { 0, 1, SEM_UNDO };
    semop(sid, &op, 1);
}

static void setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static struct block *blk(char *base, int off) { return (struct block *)(base + off); }

static int has_unprocessed(char *base)
{
    struct header *h = (struct header *)base;
    for (int off = h->first; off != 0; off = blk(base, off)->next)
        if (blk(base, off)->count > 0) return 1;
    return 0;
}

static int producer(void)
{
    int shmid = shmget(SHM_KEY, SHM_SIZE, IPC_CREAT | IPC_EXCL | 0666);
    if (shmid < 0) {
        if (errno == EEXIST) fprintf(stderr, "Производитель уже запущен (сегмент существует). Удалите: ipcrm -M 0x%x -S 0x%x\n", SHM_KEY, SEM_KEY);
        else perror("shmget");
        return 1;
    }
    int semid = semget(SEM_KEY, 1, IPC_CREAT | IPC_EXCL | 0666);
    if (semid < 0) { perror("semget"); shmctl(shmid, IPC_RMID, NULL); return 1; }
    char *base = shmat(shmid, NULL, 0);
    if (base == (void *)-1) { perror("shmat"); goto fail; }
    setup_signals();
    srand((unsigned)time(NULL) ^ (unsigned)getpid());

    memset(base, 0, SHM_SIZE);
    struct header *h = (struct header *)base;
    int off = (int)sizeof(struct header);
    h->first = off;
    struct block *prev = NULL;
    int nblocks = 0;

    while (!stop_flag) {
        int room = SHM_SIZE - off - (int)sizeof(struct block);
        if (room < (int)sizeof(int)) break;
        int maxn = room / (int)sizeof(int);
        if (maxn > MAX_PER_BLOCK) maxn = MAX_PER_BLOCK;
        int n = 1 + rand() % maxn;
        struct block *b = blk(base, off);
        b->count = n;
        b->next = 0;
        for (int i = 0; i < n; i++) b->data[i] = rand() % 1000;
        if (prev) prev->next = off;
        prev = b;
        printf("[producer] блок %d: смещение %d, элементов %d\n", ++nblocks, off, n);
        off += (int)sizeof(struct block) + n * (int)sizeof(int);
    }

    h->ready = 1;
    printf("[producer] память исчерпана, блоков: %d. Запускаю потребителей\n", nblocks);
    sem_unlock(semid);

    while (!stop_flag) {
        sleep(1);
        if (sem_lock(semid) < 0) break;
        int pending = has_unprocessed(base);
        sem_unlock(semid);
        if (!pending) { printf("[producer] все наборы обработаны\n"); break; }
        printf("[producer] есть необработанные наборы, жду...\n");
    }
    shmdt(base);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
    printf("[producer] ресурсы IPC удалены, завершение\n");
    return 0;
fail:
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
    return 1;
}

static int consumer(void)
{
    int shmid = -1, semid = -1;
    for (int i = 0; i < 10 && (shmid < 0 || semid < 0); i++) {
        shmid = shmget(SHM_KEY, 0, 0);
        semid = semget(SEM_KEY, 1, 0);
        if (shmid < 0 || semid < 0) { if (i == 0) fprintf(stderr, "[consumer %d] жду производителя...\n", (int)getpid()); sleep(1); }
    }
    if (shmid < 0 || semid < 0) { fprintf(stderr, "Производитель не запущен\n"); return 1; }
    char *base = shmat(shmid, NULL, 0);
    if (base == (void *)-1) { perror("shmat"); return 1; }
    setup_signals();
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    pid_t me = getpid();

    while (!stop_flag) {
        if (sem_lock(semid) < 0) break;
        struct header *h = (struct header *)base;
        struct block *found = NULL;
        int foundoff = 0;
        for (int off = h->first; h->ready && off != 0; off = blk(base, off)->next)
            if (blk(base, off)->count > 0) { found = blk(base, off); foundoff = off; break; }

        if (!found) {
            sem_unlock(semid);
            printf("[consumer %d] все наборы обработаны, отключаюсь\n", (int)me);
            break;
        }
        int mx = found->data[0], mn = found->data[0], n = found->count;
        for (int i = 1; i < n; i++) {
            if (found->data[i] > mx) mx = found->data[i];
            if (found->data[i] < mn) mn = found->data[i];
        }
        found->count = 0;
        sem_unlock(semid);
        printf("[consumer %d] блок @%d (%d эл.): max=%d min=%d\n", (int)me, foundoff, n, mx, mn);
        sleep(1 + rand() % 2);
    }
    shmdt(base);
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc == 2 && strcmp(argv[1], "-p") == 0) return producer();
    if (argc == 2 && strcmp(argv[1], "-c") == 0) return consumer();
    fprintf(stderr, "Использование: %s -p | -c\n", argv[0]);
    return 2;
}

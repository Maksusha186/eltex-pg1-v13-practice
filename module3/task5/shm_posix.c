#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>

#define SHM_NAME "/lab3_shm"
#define SEM_NAME "/lab3_sem"
#define SHM_SIZE 4096
#define MAX_PER_BLOCK 20

struct header { int ready; int first; };
struct block  { int count; int next; int data[]; };

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static void setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static int lock(sem_t *s)
{
    while (sem_wait(s) < 0) {
        if (errno == EINTR) { if (stop_flag) return -1; continue; }
        return -1;
    }
    return 0;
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
    sem_unlink(SEM_NAME);
    shm_unlink(SHM_NAME);
    sem_t *sem = sem_open(SEM_NAME, O_CREAT | O_EXCL, 0666, 0);
    if (sem == SEM_FAILED) { perror("sem_open"); return 1; }
    int fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0666);
    if (fd < 0) { perror("shm_open"); sem_close(sem); sem_unlink(SEM_NAME); return 1; }
    if (ftruncate(fd, SHM_SIZE) < 0) { perror("ftruncate"); goto fail; }
    char *base = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (base == MAP_FAILED) { perror("mmap"); goto fail; }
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
    sem_post(sem);

    while (!stop_flag) {
        sleep(1);
        if (lock(sem) < 0) break;
        int pending = has_unprocessed(base);
        sem_post(sem);
        if (!pending) { printf("[producer] все наборы обработаны\n"); break; }
        printf("[producer] есть необработанные наборы, жду...\n");
    }
    munmap(base, SHM_SIZE);
    sem_close(sem);
    shm_unlink(SHM_NAME);
    sem_unlink(SEM_NAME);
    printf("[producer] ресурсы удалены, завершение\n");
    return 0;
fail:
    close(fd);
    sem_close(sem);
    shm_unlink(SHM_NAME);
    sem_unlink(SEM_NAME);
    return 1;
}

static int consumer(void)
{
    sem_t *sem = SEM_FAILED;
    for (int i = 0; i < 10; i++) {
        sem = sem_open(SEM_NAME, 0);
        if (sem != SEM_FAILED) break;
        if (i == 0) fprintf(stderr, "[consumer %d] жду производителя...\n", (int)getpid());
        sleep(1);
    }
    if (sem == SEM_FAILED) { fprintf(stderr, "Производитель не запущен\n"); return 1; }
    setup_signals();
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    pid_t me = getpid();
    char *base = NULL;

    while (!stop_flag) {
        if (lock(sem) < 0) break;
        if (!base) {
            int fd = shm_open(SHM_NAME, O_RDWR, 0);
            if (fd < 0) { perror("shm_open"); sem_post(sem); break; }
            base = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            close(fd);
            if (base == MAP_FAILED) { perror("mmap"); base = NULL; sem_post(sem); break; }
        }
        struct header *h = (struct header *)base;
        struct block *found = NULL;
        int foundoff = 0;
        for (int off = h->first; h->ready && off != 0; off = blk(base, off)->next)
            if (blk(base, off)->count > 0) { found = blk(base, off); foundoff = off; break; }

        if (!found) {
            sem_post(sem);
            printf("[consumer %d] все наборы обработаны, отключаюсь\n", (int)me);
            break;
        }
        int mx = found->data[0], mn = found->data[0], n = found->count;
        for (int i = 1; i < n; i++) {
            if (found->data[i] > mx) mx = found->data[i];
            if (found->data[i] < mn) mn = found->data[i];
        }
        found->count = 0;
        sem_post(sem);
        printf("[consumer %d] блок @%d (%d эл.): max=%d min=%d\n", (int)me, foundoff, n, mx, mn);
        sleep(1 + rand() % 2);
    }
    if (base) munmap(base, SHM_SIZE);
    sem_close(sem);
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

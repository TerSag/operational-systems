#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>

#define THREADS 4
#define MAX_ACTIVE 2

#ifdef __APPLE__
static sem_t *gate;
#else
static sem_t gate_storage;
static sem_t *gate = &gate_storage;
#endif

static int active = 0;
static int max_active = 0;
static pthread_mutex_t stat_lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    long id = (long)(uintptr_t)arg;

    while (sem_wait(gate) == -1) {
        if (errno != EINTR) {
            perror("sem_wait");
            exit(EXIT_FAILURE);
        }
    }

    pthread_mutex_lock(&stat_lock);

    active++;

    if (active > max_active) {
        max_active = active;
    }

    int cur = active;

    pthread_mutex_unlock(&stat_lock);

    printf("Потік %ld увійшов, активних: %d\n", id, cur);

    struct timespec delay = {0, 50000000L};
    nanosleep(&delay, NULL);

    pthread_mutex_lock(&stat_lock);
    active--;
    pthread_mutex_unlock(&stat_lock);

    if (sem_post(gate) == -1) {
        perror("sem_post");
        exit(EXIT_FAILURE);
    }

    return NULL;
}

int main(void) {
    pthread_t threads[THREADS];

#ifdef __APPLE__
    char sem_name[32];

    snprintf(sem_name, sizeof sem_name,
             "/lab06_%ld", (long)getpid());

    gate = sem_open(sem_name, O_CREAT | O_EXCL,
                    0600, MAX_ACTIVE);

    if (gate == SEM_FAILED) {
        perror("sem_open");
        return 1;
    }

    if (sem_unlink(sem_name) == -1) {
        perror("sem_unlink");
        sem_close(gate);
        return 1;
    }
#else
    if (sem_init(gate, 0, MAX_ACTIVE) == -1) {
        perror("sem_init");
        return 1;
    }
#endif

    for (long i = 0; i < THREADS; i++) {
        if (pthread_create(&threads[i], NULL, worker,
                           (void *)(uintptr_t)i) != 0) {
            fprintf(stderr, "pthread_create failed\n");
            return 1;
        }
    }

    for (long i = 0; i < THREADS; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            fprintf(stderr, "pthread_join failed\n");
            return 1;
        }
    }

#ifdef __APPLE__
    sem_close(gate);
#else
    sem_destroy(gate);
#endif

    pthread_mutex_destroy(&stat_lock);

    printf("Максимальна кількість одночасних активних: %d (межа %d)\n",
           max_active, MAX_ACTIVE);

    return 0;
}

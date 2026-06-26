/* ============================================================
   Practical Session 3: Semaphore Implementation in C
   Objective: Compare mutex locks and semaphores for protecting
              shared resources, and experiment with counting
              semaphores.
   ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <unistd.h>

#define NUM_THREADS   10
#define INCREMENTS    200000

/* ---------- Part A: mutex vs binary semaphore on a shared counter ---------- */

long counter = 0;
pthread_mutex_t lock;
sem_t bin_sem;     /* binary semaphore used as a mutex (init = 1) */

void *increment_with_mutex(void *arg) {
    for (int i = 0; i < INCREMENTS; i++) {
        pthread_mutex_lock(&lock);
        counter++;
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

void *increment_with_semaphore(void *arg) {
    for (int i = 0; i < INCREMENTS; i++) {
        sem_wait(&bin_sem);
        counter++;
        sem_post(&bin_sem);
    }
    return NULL;
}

double run_with(void *(*fn)(void *)) {
    pthread_t threads[NUM_THREADS];
    counter = 0;
    struct timespec t0, t1;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < NUM_THREADS; i++)
        pthread_create(&threads[i], NULL, fn, NULL);
    for (int i = 0; i < NUM_THREADS; i++)
        pthread_join(threads[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    return (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;
}

/* ---------- Part B: counting semaphore allowing N threads at once ---------- */

#define POOL_SIZE   3      /* allow 3 threads to access the "resource" simultaneously */
#define WORKERS     8

sem_t pool_sem;
int active_in_pool = 0;
pthread_mutex_t print_lock;   /* just to keep printf output tidy */

void *use_resource_pool(void *arg) {
    int id = *(int *)arg;

    sem_wait(&pool_sem);                 /* take a slot in the pool */

    pthread_mutex_lock(&print_lock);
    active_in_pool++;
    printf("  Worker %d entered the pool. Active now = %d (max allowed = %d)\n",
           id, active_in_pool, POOL_SIZE);
    pthread_mutex_unlock(&print_lock);

    usleep(150000);                      /* simulate using the shared resource */

    pthread_mutex_lock(&print_lock);
    active_in_pool--;
    printf("  Worker %d left the pool.    Active now = %d\n", id, active_in_pool);
    pthread_mutex_unlock(&print_lock);

    sem_post(&pool_sem);                 /* release the slot */
    return NULL;
}

int main() {
    printf("===== Practical Session 3: Semaphore Implementation in C =====\n\n");

    /* --- Part A: correctness + performance comparison --- */
    printf("--- Part A: Mutex vs Binary Semaphore (shared counter) ---\n");
    printf("Threads = %d, Increments per thread = %d, Expected total = %d\n\n",
           NUM_THREADS, INCREMENTS, NUM_THREADS * INCREMENTS);

    pthread_mutex_init(&lock, NULL);
    double t_mutex = run_with(increment_with_mutex);
    printf("Mutex    -> final counter = %-9ld time = %.4f sec\n", counter, t_mutex);
    pthread_mutex_destroy(&lock);

    sem_init(&bin_sem, 0, 1);
    double t_sem = run_with(increment_with_semaphore);
    printf("Semaphore-> final counter = %-9ld time = %.4f sec\n", counter, t_sem);
    sem_destroy(&bin_sem);

    printf("\nBoth give the CORRECT result because both enforce mutual exclusion.\n");
    printf("Mutexes are typically a bit faster for simple binary exclusion because\n");
    printf("they are designed for the single-thread-at-a-time use case; semaphores\n");
    printf("carry extra bookkeeping (an internal count) that mutexes don't need.\n");

    /* --- Part B: counting semaphore demo --- */
    printf("\n--- Part B: Counting Semaphore (resource pool of %d, %d workers) ---\n",
           POOL_SIZE, WORKERS);

    sem_init(&pool_sem, 0, POOL_SIZE);   /* allow POOL_SIZE threads simultaneously */
    pthread_mutex_init(&print_lock, NULL);

    pthread_t workers[WORKERS];
    int ids[WORKERS];
    for (int i = 0; i < WORKERS; i++) {
        ids[i] = i + 1;
        pthread_create(&workers[i], NULL, use_resource_pool, &ids[i]);
    }
    for (int i = 0; i < WORKERS; i++)
        pthread_join(workers[i], NULL);

    sem_destroy(&pool_sem);
    pthread_mutex_destroy(&print_lock);

    printf("\nAt no point did 'Active now' exceed %d, even with %d competing workers.\n",
           POOL_SIZE, WORKERS);

    printf("\n--- Key Takeaway ---\n");
    printf("Semaphores are more flexible (they can act as counting locks that allow\n");
    printf("N concurrent accessors), while mutexes are simpler and slightly cheaper\n");
    printf("for plain binary (one-at-a-time) exclusion.\n");

    printf("\n--- Discussion: When would you use a counting semaphore over a mutex? ---\n");
    printf("Use a counting semaphore when more than one thread is ALLOWED to use a\n");
    printf("resource at the same time, but only up to a fixed limit. Examples:\n");
    printf(" - A pool of 5 database connections shared by many worker threads.\n");
    printf(" - A printer queue that can service 2 print jobs concurrently.\n");
    printf(" - Limiting concurrent API calls to a rate-limited external service.\n");
    printf("A mutex only ever allows exactly ONE thread in, so it can't express\n");
    printf("'up to N at a time' the way a counting semaphore naturally can.\n");

    return 0;
}

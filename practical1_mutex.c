/* ============================================================
   Practical Session 1: Mutex Lock Demonstration
   Objective: Demonstrate mutual exclusion using pthread mutex locks
   ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>

#define NUM_THREADS     10
#define INCREMENTS      2000     /* each thread increments this many times */

long counter = 0;                /* shared counter */
pthread_mutex_t lock;            /* mutex to protect the counter */
int use_mutex = 1;               /* toggle: 1 = use mutex, 0 = no mutex */

/* Thread function: increments the shared counter INCREMENTS times */
void *increment_counter(void *arg) {
    for (int i = 0; i < INCREMENTS; i++) {
        if (use_mutex) {
            pthread_mutex_lock(&lock);   /* enter critical section */
            counter++;                    /* protected increment */
            pthread_mutex_unlock(&lock); /* leave critical section */
        } else {
            /* UNPROTECTED increment -> race condition.
               We split it into read / yield / write so the race
               is visible even on a single-core machine (the OS
               scheduler will interleave threads between the steps). */
            long temp = counter;
            sched_yield();
            temp = temp + 1;
            counter = temp;
        }
    }
    return NULL;
}

void run_experiment(int with_mutex) {
    pthread_t threads[NUM_THREADS];
    counter = 0;
    use_mutex = with_mutex;

    if (with_mutex) pthread_mutex_init(&lock, NULL);

    for (int i = 0; i < NUM_THREADS; i++)
        pthread_create(&threads[i], NULL, increment_counter, NULL);

    for (int i = 0; i < NUM_THREADS; i++)
        pthread_join(threads[i], NULL);

    if (with_mutex) pthread_mutex_destroy(&lock);

    long expected = (long)NUM_THREADS * INCREMENTS;
    printf("%-18s | Final counter = %-10ld | Expected = %-10ld | %s\n",
           with_mutex ? "WITH mutex" : "WITHOUT mutex",
           counter, expected,
           (counter == expected) ? "CORRECT" : "INCORRECT (race condition!)");
}

int main() {
    printf("===== Practical Session 1: Mutex Lock Demonstration =====\n");
    printf("Threads = %d, Increments per thread = %d\n\n", NUM_THREADS, INCREMENTS);

    run_experiment(0);   /* WITHOUT mutex - expect incorrect result */
    run_experiment(1);   /* WITH mutex    - expect correct result   */

    printf("\nNote: Run this program multiple times without the mutex -\n");
    printf("you will likely get a DIFFERENT incorrect value each time,\n");
    printf("because thread scheduling is non-deterministic.\n");
    return 0;
}

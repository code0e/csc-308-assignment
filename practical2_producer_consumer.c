/* ============================================================
   Practical Session 2: Producer-Consumer Simulation
   Objective: Implement the Producer-Consumer problem using
              POSIX semaphores and a fixed-size circular buffer.
   ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>

#define BUFFER_SIZE   5     /* size of the circular buffer (N) */
#define NUM_ITEMS     10    /* total items the producer will create */

int buffer[BUFFER_SIZE];
int in = 0;        /* next free slot to write into  */
int out = 0;       /* next filled slot to read from */
int count = 0;     /* number of items currently in the buffer (for display only) */

sem_t mutex;    /* binary semaphore: protects access to the buffer  -> init 1 */
sem_t empty;    /* counts empty slots                                -> init N */
sem_t full;     /* counts filled slots                               -> init 0 */

void *producer(void *arg) {
    for (int i = 1; i <= NUM_ITEMS; i++) {
        sem_wait(&empty);          /* wait until there is an empty slot   */
        sem_wait(&mutex);          /* enter critical section              */

        buffer[in] = i;
        count++;
        printf("[Producer] produced item %-3d -> slot[%d]   (buffer now has %d/%d items)\n",
               i, in, count, BUFFER_SIZE);
        in = (in + 1) % BUFFER_SIZE;

        sem_post(&mutex);          /* leave critical section              */
        sem_post(&full);           /* signal one more filled slot         */

        usleep(50000);             /* simulate variable production speed  */
    }
    printf("[Producer] finished producing %d items.\n", NUM_ITEMS);
    return NULL;
}

void *consumer(void *arg) {
    for (int i = 1; i <= NUM_ITEMS; i++) {
        sem_wait(&full);           /* wait until there is a filled slot   */
        sem_wait(&mutex);          /* enter critical section              */

        int item = buffer[out];
        count--;
        printf("\t[Consumer] consumed item %-3d <- slot[%d]   (buffer now has %d/%d items)\n",
               item, out, count, BUFFER_SIZE);
        out = (out + 1) % BUFFER_SIZE;

        sem_post(&mutex);          /* leave critical section              */
        sem_post(&empty);          /* signal one more empty slot          */

        usleep(120000);            /* consumer is slower than producer    */
    }
    printf("[Consumer] finished consuming %d items.\n", NUM_ITEMS);
    return NULL;
}

int main() {
    pthread_t prod_thread, cons_thread;

    printf("===== Practical Session 2: Producer-Consumer Simulation =====\n");
    printf("Buffer size = %d, Items to produce/consume = %d\n\n", BUFFER_SIZE, NUM_ITEMS);

    sem_init(&mutex, 0, 1);              /* mutex starts unlocked (1)      */
    sem_init(&empty, 0, BUFFER_SIZE);    /* all N slots start empty        */
    sem_init(&full,  0, 0);              /* 0 slots start filled           */

    pthread_create(&prod_thread, NULL, producer, NULL);
    pthread_create(&cons_thread, NULL, consumer, NULL);

    pthread_join(prod_thread, NULL);
    pthread_join(cons_thread, NULL);

    sem_destroy(&mutex);
    sem_destroy(&empty);
    sem_destroy(&full);

    printf("\nAll items produced and consumed. No deadlock, no overflow, no race.\n");
    return 0;
}

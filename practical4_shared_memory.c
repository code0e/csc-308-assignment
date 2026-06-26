/* ============================================================
   Practical Session 4: Shared Memory Programming
   Objective: Implement inter-process communication (IPC) using
              System V shared memory (shmget/shmat), synchronized
              with POSIX semaphores placed inside the shared
              segment itself.

   Roles:
     PARENT = writer  -> writes a message + counter into shared memory
     CHILD  = reader  -> reads it and prints it

   Synchronization:
     sem_ready : posted by parent when new data has been written
     sem_done  : posted by child when it has finished reading
   This ping-pong prevents the child from reading stale/half-written
   data, and prevents the parent from overwriting data the child
   hasn't read yet (the classic IPC race this slide is about).
   ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <semaphore.h>

#define MSG_SIZE     256
#define NUM_ROUNDS   5

/* This whole struct lives INSIDE the shared memory segment.
   Because the semaphores are stored in shared memory (not on
   the stack/heap of a single process) and initialized with
   pshared=1, both the parent and the child can wait/post on
   the very same semaphore objects. */
typedef struct {
    sem_t sem_ready;        /* parent -> child: "data is ready to read" */
    sem_t sem_done;         /* child -> parent: "I'm done, you may write again" */
    int   round;
    char  message[MSG_SIZE];
} shared_data_t;

int main() {
    setvbuf(stdout, NULL, _IOLBF, 0);   /* line-buffer stdout so fork() doesn't
                                            duplicate any unflushed output */
    printf("===== Practical Session 4: Shared Memory Programming =====\n\n");

    /* ---- Step 1: shmget() - create a shared memory segment ---- */
    int shmid = shmget(IPC_PRIVATE, sizeof(shared_data_t), IPC_CREAT | 0666);
    if (shmid < 0) {
        perror("shmget failed");
        exit(1);
    }
    printf("[Setup] Shared memory segment created. shmid = %d, size = %zu bytes\n",
           shmid, sizeof(shared_data_t));

    /* ---- Step 2: shmat() - attach in the PARENT first ---- */
    shared_data_t *shm = (shared_data_t *) shmat(shmid, NULL, 0);
    if (shm == (void *) -1) {
        perror("shmat failed (parent)");
        exit(1);
    }

    /* Initialize the semaphores ONCE, before fork(), with pshared=1
       so they work correctly across process boundaries. */
    sem_init(&shm->sem_ready, 1, 0);   /* starts at 0: no data ready yet   */
    sem_init(&shm->sem_done,  1, 0);   /* starts at 0: child hasn't read   */
    shm->round = 0;
    memset(shm->message, 0, MSG_SIZE);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork failed");
        exit(1);
    }

    if (pid == 0) {
        /* ================= CHILD PROCESS (reader) ================= */

        /* ---- Step 2 (again): shmat() - attach explicitly in the CHILD too ----
           Even though fork() already gave the child the inherited mapping,
           we re-attach explicitly here to show the step the slide asks for,
           and because this is exactly what you'd do if the child were a
           completely unrelated process that only knew the shmid. */
        shared_data_t *cshm = (shared_data_t *) shmat(shmid, NULL, 0);
        if (cshm == (void *) -1) {
            perror("shmat failed (child)");
            exit(1);
        }

        for (int i = 0; i < NUM_ROUNDS; i++) {
            sem_wait(&cshm->sem_ready);              /* wait for parent's data */

            /* ---- Step 3: read data written by the other process ---- */
            printf("\t[Child]  Round %d: read message -> \"%s\"\n",
                   cshm->round, cshm->message);

            sem_post(&cshm->sem_done);               /* tell parent: go ahead, write next */
        }

        /* ---- Step 5 (child's part): detach when finished ---- */
        shmdt(cshm);
        printf("\t[Child]  Detached from shared memory. Exiting.\n");
        exit(0);

    } else {
        /* ================= PARENT PROCESS (writer) ================= */

        for (int i = 1; i <= NUM_ROUNDS; i++) {
            char buf[MSG_SIZE];
            snprintf(buf, MSG_SIZE, "Hello from parent, message #%d (PID %d)", i, getpid());

            /* ---- Step 3: write data for the other process to read ---- */
            strncpy(shm->message, buf, MSG_SIZE - 1);
            shm->round = i;

            printf("[Parent] Round %d: wrote message -> \"%s\"\n", i, shm->message);

            /* ---- Step 4: synchronize access using semaphores ---- */
            sem_post(&shm->sem_ready);   /* signal child: data ready */
            sem_wait(&shm->sem_done);    /* wait for child to finish reading */
        }

        /* Wait for child to fully exit before cleaning up shared resources */
        wait(NULL);

        /* ---- Step 5: clean up ---- */
        sem_destroy(&shm->sem_ready);
        sem_destroy(&shm->sem_done);

        shmdt(shm);                       /* detach parent's pointer            */
        shmctl(shmid, IPC_RMID, NULL);    /* mark segment for destruction        */

        printf("\n[Parent] Shared memory detached and removed (shmid %d). Done.\n", shmid);
    }

    return 0;
}

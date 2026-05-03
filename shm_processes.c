#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>

// Shared memory structure definition
typedef struct {
    int bankAccount;
    sem_t mutex;
} SharedData;

// Global pointers for the signal handler
SharedData *shared_global = NULL;
pid_t parent_pid;

// Function Prototypes
void dad_process(SharedData *shared);
void student_process(SharedData *shared);
void mom_process(SharedData *shared);
void cleanup_handler(int sig);

int main(int argc, char *argv[]) {
    int num_parents = 1;
    int num_students = 1;

    // Store the main parent's PID so the signal handler knows who is boss
    parent_pid = getpid();

    // Register signal handlers for graceful termination
    signal(SIGINT, cleanup_handler);
    signal(SIGTERM, cleanup_handler);

    // Parse command line arguments if provided (Extra Credit handling)
    if (argc >= 3) {
        num_parents = atoi(argv[1]);
        num_students = atoi(argv[2]);
    }

    // Set up anonymous shared memory
    SharedData *shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) {
        perror("mmap failed");
        exit(1);
    }
    
    // Assign to global variable so the signal handler can clean it up later
    shared_global = shared;

    // Initialize the bank account
    shared->bankAccount = 0;

    // Initialize the unnamed semaphore in shared memory (1 for a mutual exclusion lock)
    if (sem_init(&shared->mutex, 1, 1) == -1) {
        perror("sem_init failed");
        exit(1);
    }

    // Fork Mom Process if num_parents is 2
    if (num_parents == 2) {
        pid_t mom_pid = fork();
        if (mom_pid < 0) {
            perror("Fork failed for Mom process");
            exit(1);
        } else if (mom_pid == 0) {
            mom_process(shared);
            exit(0);
        }
    }

    // Fork N Student Processes
    for (int i = 0; i < num_students; i++) {
        pid_t student_pid = fork();
        if (student_pid < 0) {
            perror("Fork failed for Student process");
            exit(1);
        } else if (student_pid == 0) {
            student_process(shared);
            exit(0);
        }
    }

    // The main parent process takes on the role of Dear Old Dad
    dad_process(shared);

    return 0;
}

// Signal handler to gracefully clean up shared memory
void cleanup_handler(int sig) {
    // Only the original parent process should clean up the shared resources
    if (getpid() == parent_pid) {
        printf("\nCaught signal %d. Parent cleaning up shared resources and terminating...\n", sig);
        if (shared_global != NULL) {
            sem_destroy(&shared_global->mutex);
            munmap(shared_global, sizeof(SharedData));
        }
        // Send termination signal to all processes in the current process group
        kill(0, SIGTERM); 
    }
    exit(0); // All processes (parent and children) exit here
}

void dad_process(SharedData *shared) {
    srand(time(NULL) ^ getpid()); 
    
    while (1) {
        sleep(rand() % 6); // Sleep 0 - 5 seconds
        printf("Dear Old Dad: Attempting to Check Balance\n");

        int decision = rand() % 2;

        sem_wait(&shared->mutex);
        int localBalance = shared->bankAccount;

        if (decision == 0) { 
            if (localBalance < 100) {
                int amount = rand() % 101;
                if (amount % 2 == 0) {
                    localBalance += amount;
                    printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, localBalance);
                    shared->bankAccount = localBalance;
                } else {
                    printf("Dear old Dad: Doesn't have any money to give\n");
                }
            } else {
                printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n", localBalance);
            }
        } else {
            printf("Dear Old Dad: Last Checking Balance = $%d\n", localBalance);
        }

        sem_post(&shared->mutex);
    }
}

void student_process(SharedData *shared) {
    srand(time(NULL) ^ getpid());
    
    while (1) {
        sleep(rand() % 6); // Sleep 0 - 5 seconds
        printf("Poor Student: Attempting to Check Balance\n");

        int decision = rand() % 2;

        sem_wait(&shared->mutex);
        int localBalance = shared->bankAccount;

        if (decision == 0) { 
            int need = rand() % 51; 
            printf("Poor Student needs $%d\n", need);
            
            if (need <= localBalance) {
                localBalance -= need;
                printf("Poor Student: Withdraws $%d / Balance = $%d\n", need, localBalance);
                shared->bankAccount = localBalance; 
            } else {
                printf("Poor Student: Not Enough Cash ($%d)\n", localBalance);
            }
        } else { 
            printf("Poor Student: Last Checking Balance = $%d\n", localBalance);
        }

        sem_post(&shared->mutex);
    }
}

void mom_process(SharedData *shared) {
    srand(time(NULL) ^ getpid());
    
    while (1) {
        sleep(rand() % 11); // Sleep 0 - 10 seconds
        printf("Lovable Mom: Attempting to Check Balance\n");

        sem_wait(&shared->mutex);
        int localBalance = shared->bankAccount;

        if (localBalance <= 100) {
            int amount = rand() % 126; 
            localBalance += amount;
            printf("Lovable Mom: Deposits $%d / Balance = $%d\n", amount, localBalance);
            shared->bankAccount = localBalance; 
        }

        sem_post(&shared->mutex);
    }
}
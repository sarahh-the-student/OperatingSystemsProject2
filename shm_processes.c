#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <semaphore.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>

void StudentProcess(int [], int id);
void DadProcess(int []);
void MomProcess(int []);

int main(int argc, char *argv[]) {
    int ShmID;
    int *ShmPTR;
    pid_t pid;
    sem_t *mutex;

    if (argc != 3) {
        printf("Usage: %s <ParentCode> <ChildCount>\n", argv[0]);
        printf("Example: %s 1 3  (1 Dad, 3 Students)\n", argv[0]);
        printf("Example: %s 2 10 (1 Dad, 1 Mom, 10 Students)\n", argv[0]);
        exit(1);
    }

    int numParents = atoi(argv[1]);
    int numChildren = atoi(argv[2]);

    // 1. Create Shared Memory for BankAccount (1 integer)
    ShmID = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | 0666);
    if (ShmID < 0) {
        printf("*** shmget error (server) ***\n");
        exit(1);
    }

    // 2. Attach Shared Memory
    ShmPTR = (int *) shmat(ShmID, NULL, 0);
    if (*ShmPTR == -1) {
        printf("*** shmat error (server) ***\n");
        exit(1);
    }

    // 3. Initialize BankAccount to 0
    ShmPTR[0] = 0; 

    // 4. Create/Open Semaphore
    // Initialize to 1 (Mutex)
    if ((mutex = sem_open("bank_semaphore", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("semaphore initialization");
        exit(1);
    }

    // --- FORK DAD ---
    // We always have at least one parent (Dad) based on instructions
    if (fork() == 0) {
        DadProcess(ShmPTR);
        exit(0);
    }

    // --- FORK MOM ---
    // If first argument is 2, we add Mom
    if (numParents == 2) {
        if (fork() == 0) {
            MomProcess(ShmPTR);
            exit(0);
        }
    }

    // --- FORK STUDENTS ---
    // Loop to create N students
    for (int i = 0; i < numChildren; i++) {
        if (fork() == 0) {
            StudentProcess(ShmPTR, i + 1); // Pass an ID for clarity
            exit(0);
        }
    }

    // Main Server Process waits forever (or until interrupted)
    // We wait for all children to avoid zombies, though these loops are infinite.
    while(wait(NULL) > 0);
    
    // Cleanup
    shmdt((void *) ShmPTR);
    shmctl(ShmID, IPC_RMID, NULL);
    sem_unlink("bank_semaphore");
    printf("Server exits...\n");
    exit(0);
}

void DadProcess(int SharedMem[]) {
    int localBalance;
    int amount;
    sem_t *mutex;

    if ((mutex = sem_open("bank_semaphore", 0)) == SEM_FAILED) {
        perror("dad semaphore open");
        exit(1);
    }

    srand(getpid()); 

    while(1) {
        sleep(rand() % 6); // Sleep 0-5
        printf("Dear Old Dad: Attempting to Check Balance\n");

        sem_wait(mutex); // ENTER CRITICAL SECTION
        localBalance = SharedMem[0];

        if (rand() % 2 == 0) { // Even: Attempt Deposit
            if (localBalance < 100) {
                amount = rand() % 101; // 0-100
                if (amount % 2 == 0) {
                    localBalance += amount;
                    printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, localBalance);
                    SharedMem[0] = localBalance;
                } else {
                    printf("Dear old Dad: Doesn't have any money to give\n");
                }
            } else {
                printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n", localBalance);
            }
        } else { 
            printf("Dear Old Dad: Last Checking Balance = $%d\n", localBalance);
        }
        sem_post(mutex); // EXIT CRITICAL SECTION
    }
}

void MomProcess(int SharedMem[]) {
    int localBalance;
    int amount;
    sem_t *mutex;

    if ((mutex = sem_open("bank_semaphore", 0)) == SEM_FAILED) {
        perror("mom semaphore open");
        exit(1);
    }

    srand(getpid() + 100); 

    while(1) {
        sleep(rand() % 11); // Sleep 0-10
        printf("Lovable Mom: Attempting to Check Balance\n");

        sem_wait(mutex); // ENTER CRITICAL SECTION
        localBalance = SharedMem[0];

        if (localBalance <= 100) {
            amount = rand() % 126; // 0-125
            localBalance += amount;
            printf("Lovable Mom: Deposits $%d / Balance = $%d\n", amount, localBalance);
            SharedMem[0] = localBalance;
        } 
        // Mom doesn't have an "else" print statement in the instructions,
        // she just checks and deposits if needed.
        
        sem_post(mutex); // EXIT CRITICAL SECTION
    }
}

void StudentProcess(int SharedMem[], int id) {
    int localBalance;
    int need;
    sem_t *mutex;

    if ((mutex = sem_open("bank_semaphore", 0)) == SEM_FAILED) {
        perror("student semaphore open");
        exit(1);
    }

    // Unique seed based on PID and ID to ensure students differ
    srand(getpid() * id); 

    while(1) {
        sleep(rand() % 6); // Sleep 0-5
        printf("Poor Student #%d: Attempting to Check Balance\n", id);

        sem_wait(mutex); // ENTER CRITICAL SECTION
        localBalance = SharedMem[0];

        if (rand() % 2 == 0) { // Even: Withdraw
            need = rand() % 51; // 0-50
            printf("Poor Student #%d needs $%d\n", id, need);
            
            if (need <= localBalance) {
                localBalance -= need;
                printf("Poor Student #%d: Withdraws $%d / Balance = $%d\n", id, need, localBalance);
                SharedMem[0] = localBalance; 
            } else {
                printf("Poor Student #%d: Not Enough Cash ($%d)\n", id, localBalance);
            }
        } else { 
            printf("Poor Student #%d: Last Checking Balance = $%d\n", id, localBalance);
        }
        sem_post(mutex); // EXIT CRITICAL SECTION
    }
}
/*Implementation file that contains IPC & Hashing*/
#define _GNU_SOURCE
#include "common.h"
#include "errexit.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <string.h>
#include <unistd.h>


// Wait on a semaphore, retrying if interrupted by a signal
void P(sem_t *semaphore) {
    while(sem_wait(semaphore) < 0) {
        if (errno != EINTR) {
            die("sem_wait failed"); 
        }
    }
}


// Post to a semaphore, retrying if interrupted by a signal
void V(sem_t *semaphore) {
    if (sem_post(semaphore) < 0) {
        die("sem_post failed");
    }
}
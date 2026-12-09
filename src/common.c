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


// Hash function that generates a unique name for the shared memory segment based on the provided name
unsigned long hash(const char *data, size_t size) {

    unsigned long hash = 5381; // Initialize hash value to a prime number
    for (size_t i = 0; i < size; i++) {
        hash = ((hash << 5) + hash) + (unsigned char)data[i]; // hash * 33 + c
    }
    return hash;
}
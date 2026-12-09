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


// Channel send/recv
// Look: Terminate flag is checked after P(empty)/P(full) so that if wake_all is called, the process can exit gracefully without getting stuck in a semaphore wait.
int chan_send(Channel *c, IPCShared *ipc, const Message *message) {

    P(&c->empty); // Wait for an empty slot in the channel

    if (ipc->terminate) { // Check if termination is requested
        V(&c->empty); // Release the empty slot semaphore
        return -1; // Indicate termination
    }

    P()(&c->sem_mutex); // Lock the channel for exclusive access
    c->message_slot = *message; // Copy the message into the channel's message slot
    V(&c->sem_mutex); // Unlock the channel

    V(&c->sem_full); // Signal that a new message is available in the channel
    return 0;
}


int chan_recv(Channel *c, IPCShared *ipc, Message *message) {

    P(&c->sem_full); // Wait for a filled slot in the channel

    if (ipc->terminate) { // Check if termination is requested
        V(&c->sem_full); // Release the full slot semaphore
        return -1; // Indicate termination
    }

    P(&c->sem_mutex); // Lock the channel for exclusive access
    *message = c->message_slot; // Copy the message from the channel's message slot
    V(&c->sem_mutex); // Unlock the channel

    V(&c->sem_empty); // Signal that an empty slot is now available in the channel
    return 0;
}


// Function to detach the shared memory segment associated with the IPCShared structure
void ipc_detach(IPCShared *ipc_shared) {
    if (ipc_shared && ipc_shared != MAP_FAILED) {
        munmap(ipc_shared, sizeof(IPCShared)); // Detach the shared memory segment 
    }
}


// Function to destroy the shared memory segment associated with the IPCShared structure
void ipc_destroy(IPCShared *ipc_shared) {
    if (!ipc_shared || ipc_shared == MAP_FAILED) {
        return; // If the pointer is NULL or invalid, do nothing
    }

    munmap(ipc_shared, sizeof(IPCShared)); // Detach the shared memory segment
    if (shm_unlink(SHM_NAME) < 0 && errno != ENOENT) { // Unlink the shared memory segment
        die("shm_unlink failed"); // If unlinking fails, terminate with an error
    }
}
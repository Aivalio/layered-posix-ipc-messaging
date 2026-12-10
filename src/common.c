/*Implementation file that contains IPC & Hashing*/
#define _GNU_SOURCE
#include "common.h"
#include "errexit.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <string.h>
#include <unistd.h>


// Helper function for Channels array of pointers to avoid code duplication
typedef void(*channel_fn)(Channel *ch, void *ctx);


// Function to apply a function to all channels in the IPCShared structure
static void for_each_channel(IPCShared *ipc_shared, channel_fn fn, void *ctx) {

    if (!ipc_shared || !fn) {
        return; // If the IPCShared pointer or function pointer is NULL, do nothing
    }

    // Create an array of pointers to all IPC Channels
    Channel *channels[] = {
        &ipc_shared->p1_enc1_fwd,
        &ipc_shared->p1_enc1_bwd,
        &ipc_shared->enc1_chan_fwd,
        &ipc_shared->enc1_chan_bwd,
        &ipc_shared->chan_enc2_fwd,
        &ipc_shared->chan_enc2_bwd,
        &ipc_shared->enc2_p2_fwd,
        &ipc_shared->enc2_p2_bwd
    };

    // Apply the provided function to each channel in the array
    size_t count = sizeof(channels) / sizeof(channels[0]);
    for (size_t i = 0; i < count; i++) {
        fn(channels[i], ctx);
    }
}


// Function to wake a channel
static void wake_channel(Channel *ch, void *ctx) {
    (void) ctx;
    if (!ch)
    {
        return; // If the channel pointer is NULL, do nothing
    }
    sem_post(&ch->sem_empty); // Post to the empty semaphore to unblock any waiting senders
    sem_post(&ch->sem_full);  // Post to the full semaphore to unblock any waiting receivers
}


// Function to initialize a channel
static void init_channel(Channel *ch, void *ctx) {
    (void) ctx;

    if (sem_init(&ch->sem_empty, 1, 1) < 0) { // Initialize empty semaphore to 1
        die("sem_init failed for sem_empty");
    }
    if (sem_init(&ch->sem_full, 1, 0) < 0) { // Initialize full semaphore to 0
        die("sem_init failed for sem_full");
    }
    if (sem_init(&ch->sem_mutex, 1, 1) < 0) { // Initialize mutex semaphore to 1
        die("sem_init failed for sem_mutex");
    }
    memset(&ch->message_slot, 0, sizeof(Message)); // Clear the message slot
}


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

    P(&c->sem_empty); // Wait for an empty slot in the channel

    if (ipc->terminate) { // Check if termination is requested
        V(&c->sem_empty); // Release the empty slot semaphore
        return -1; // Indicate termination
    }

    P(&c->sem_mutex); // Lock the channel for exclusive access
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


// Function to post to all semaphores to unblock any waiting processes, allowing them to check the terminate flag and exit gracefully.
void wake_all(IPCShared *ipc_shared) {
    for_each_channel(ipc_shared, wake_channel, NULL);
}



// IPC Lifecycle modeling & implementation
static void init_channels(IPCShared * ipc_shared) {
    for_each_channel(ipc_shared, init_channel, NULL);
    ipc_shared->terminate = 0;
    ipc_shared->max_retries = 1;
    ipc_shared->corruption_p = 0.0;
}


// Function to crete a new shared memory segment for IPC and initialize it
IPCShared* create_ipc_shared() {                                                                                                                                                                                                                                                 
                                                                                                                                              
    int fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0600); // Create or open the shared memory object                                  
    if(fd<0) {                                                                                                                                
        if(errno == EEXIST) { // If the shared memory object already exists, it indicates a stale run                                         
            fprintf(stderr,                                                                                                                   
                    "start: %s already exists (stale run).\n"                                                                                 
                    "       Remove it with:   rm /dev/shm%s\n"                                                                                
                    "       then re-run ./start\n",                                                                                           
                    SHM_NAME, SHM_NAME);                                                                                                      
            exit(EXIT_FAILURE);                                                                                                               
        }                                                                                                                                     
        die("shm_open failed");                                                                                                               
    }                                                                                                                                         
        
    // Define the size of the Shared Memory Segment to match the size of the IPCShared structure
    if(ftruncate(fd, sizeof(IPCShared)) < 0) {                                                                                                
        shm_unlink(SHM_NAME); // Unlink the shared memory object if ftruncate fails                                                           
        die("ftruncate failed");                                                                                                              
    }                                                                                                                                         
                                                                                                                                                                                                                                                                                            
    // Map the shared memory object into the process's address space
    IPCShared*ipc_shared = mmap(NULL, sizeof(IPCShared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); // Map the shared memory object into the                                                                                                                                                                                                                                                                                     
    if(ipc_shared == MAP_FAILED) {                                                                                                            
        shm_unlink(SHM_NAME); // Unlink the shared memory object if mmap fails                                                                
        die("mmap failed");                                                                                                                   
    }                                                                                                                                         
                                                                                                                                                                                                                                                                                          
    close(fd); // Close the file descriptor for the shared memory object to avoid leaking it                                                                                                                               
                                                                                                                                                                                                                                                                                          
    init_channels(ipc_shared); // Initialize the channels in the shared memory segment                                                        
    return ipc_shared;           
}          


// Function to attach to an existing shared memory segment for IPC                                                                                                                                                                                                                                                                    
IPCShared* attach_ipc_shared() {                                                                                                                                     
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           
    int fd = shm_open(SHM_NAME, O_RDWR, 0600); // Open the existing shared memory object                                                                                                                                                                                                                                                
    if(fd<0) { // If the shared memory object does not exist, it indicates that the start process is not running                                                                                                                                                                                                                         
        fprintf(stderr, "shm_open: is `./start` running?\n");                                                                                                                                                                                                                                                                            
        die("shm_open");                                                                                                                                                                                                                                                                                                                 
    }                                                                                                                                                                
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              
    IPCShared*ipc_shared = mmap(NULL, sizeof(IPCShared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); // Map the shared memory object into the process's address space
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               
    if(ipc_shared == MAP_FAILED) {                                                                                                                                                                                                                                                                                                       
        die("mmap failed");                                                                                                                                                                                                                                                                                                               
    }                                                                                                                                                                
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               
    close(fd);                                                                                                                                                                                                                                                                                                                           
    return ipc_shared;                                                                                                                                                                                                                                                                                                                   
}                                                                                                                                                                    
                                                                                                                                                                     
                                                                                                                                                                     
                                                                                                                                                                     
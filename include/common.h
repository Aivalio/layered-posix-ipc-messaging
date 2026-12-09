/*common.h header file - Includes shared types, IPC wrappers and hashing process*/                       
/*                                                                                                       
Run usage: By start, proc, enc, chan                                                                     
Look: POSIX shm (shm_open + mmap MAP_SHARED) + POSIX unnamed semaphores (pshared=1) in the shared segment
*/    

#ifndef _COMMON_H_
#define _COMMON_H_

#include <pthread.h> // For threads
#include <semaphore.h> // For semaphores
#include <stddef.h> // For fixed-width integer types

#include <string.h> // For memset, memcpy, etc.

#define MAX_MESSAGE_SIZE 1024 // Maximum size of the message payload
#define SHM_NAME "/ipc_shm" // Name of the shared memory object


// Message types for IPC - Covered with an enumeration for better type safety and readability
enum message_type {
    MESSAGE_NONE = 0;     // Process-Local message type, no message
        MESSAGE_DATA = 1; // User data, hashed by ENC, corrupted by CHAN
        MESSAGE_ACK;      // Success, not corrupted
        MESSAGE_NACK;     // Failure, not corrupted
        MESSAGE_TERM;     // Termination message, not corrupted
}


// Message Struct - The packet unit of the IPC
typedef struct Message {
    int type; // Message type, using the message_type enum
    size_t size; // Size of the data in bytes
    unsigned long checksum; // Checksum for data integrity verification
    char payload[MAX_MESSAGE_SIZE]; // Payload data, up to MAX_MESSAGE_SIZE bytes
} Message;


// Channel struct - Represents the communication channel between processes
typedef struct Channel {
    sem_t empty; // Semaphore to indicate empty slots in the channel
    sem_t full; // Semaphore to indicate filled slots in the channel
    sem_t mutex; // Semaphore for mutual exclusion when accessing the channel
    Message message_slot; // Single message slot for the channel
} Channel;


// Shared POSIX Segment                                                                               
typedef struct ipc_shared {                               
    volatile int   terminate; // Flag to indicate termination - Volatile to prevent compiler opt
    int            max_retries; // Maximum number of retries for message transmission           
    double         corruption_p; // Probability of message corruption in the channel1           
                                                                                                
                                                                                                
    Channel p1_enc1_fwd;    /* P1  → ENC1 */                                                    
    Channel p1_enc1_bwd;    /* ENC1 → P1  */                                                    
    Channel enc1_chan_fwd;  /* ENC1 → CHAN */                                                   
    Channel enc1_chan_bwd;  /* CHAN → ENC1 */                                                   
    Channel chan_enc2_fwd;  /* CHAN → ENC2 */                                                   
    Channel chan_enc2_bwd;  /* ENC2 → CHAN */                                                   
    Channel enc2_p2_fwd;    /* ENC2 → P2  */                                                    
    Channel enc2_p2_bwd;    /* P2  → ENC2 */                                                    
} IPCShared;                                                                                    
                                                                                                
                                                                                                                                                                                        
/* Semaphores (EINTR)*/                                                                         
void P(sem_t*semaphore);                                                                        
void V(sem_t*semaphore);                                                                       
                                                                                                
                                                                                                                                                                                            
/*Hash function*/                                                                               
unsigned long hash(const char*data, size_t size);                                               
                                                                                                
                                                                                                                                                                                                
/*IPC Lifecycle*/                                                                               
IPCShared* create_ipc_shared();                                                                 
IPCShared* attach_ipc_shared();                                                                 
void ipc_detach(IPCShared*ipc_shared);                                                          
void ipc_destroy(IPCShared*ipc_shared);                                                         
                                                                                                
                                                                                                                                                                                               
/*Channels - If -1, then terminate */                                                           
int chan_send(Channel *c, IPCShared *ipc, const Message *m);                                    
int chan_recv(Channel *c, IPCShared *ipc, Message *m);                                          
                                                                                                
                                                                                                                                                    
/*Shutdown function*/                                                                           
void wake_all(IPCShared*ipc_shared);    


#endif // _COMMON_H_
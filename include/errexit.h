#ifndef _ERREXIT_H_
#define _ERREXIT_H_

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>


// Classis die function that prints an error message and exits the program with a failure status.
static inline void die(const char *message) {
    perror(message);
    exit(EXIT_FAILURE);
}


#endif // _ERREXIT_H_
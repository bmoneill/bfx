#ifndef BFX_LANGS_BRAINFORK_H
#define BFX_LANGS_BRAINFORK_H

#include "bfx.h"
#include "util.h"

#include <pthread.h>

/**
 * @brief Data structure for managing Brainfork threads
 */
typedef struct {
    size_t          running; //!< Number of threads that have not finished
    pthread_t       finished; //!< Last thread to finish, which has not been joined yet
    bool            has_finished; //!< Whether finished holds a thread
    pthread_mutex_t lock; //!< Guards all other fields
    pthread_cond_t  all_finished; //!< Signalled when no threads are running
    BFX_Error       error; //!< First error returned by a child thread
} BFX_BrainforkData;

BFX_Error bfx_brainfork_init(BFX*);
BFX_Error bfx_brainfork_run(BFX*);
void*     bfx_brainfork_run_child(void*);
void      bfx_brainfork_free(BFX*);

/* ops */
BFX_Error bfx_op_brainfork_fork(BFX*, BFX_FileIndex*);

#endif

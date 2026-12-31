#include "bfx.h"

#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#ifndef BFX_EXAMPLES_DIR
#define BFX_EXAMPLES_DIR "examples/"
#endif

#define BUFFER_LENGTH 1024
#define PATH_LENGTH   4096

#ifdef WIN32
#define REDIRECT_STDOUT                                                                            \
    do {                                                                                           \
    } while (0);
#define RESTORE_STDOUT                                                                             \
    do {                                                                                           \
    } while (0);
#define WRITE_TO_STDIN(s)                                                                          \
    do {                                                                                           \
    } while (0);
#else
#define REDIRECT_STDOUT redirect_stdout();
#define RESTORE_STDOUT  restore_stdout();

#define WRITE_TO_STDIN(s)                                                                          \
    int fds[2];                                                                                    \
    pipe(fds);                                                                                     \
    write(fds[1], s, strlen(s));                                                                   \
    close(fds[1]);                                                                                 \
    dup2(fds[0], STDIN_FILENO);                                                                    \
    close(fds[0]);                                                                                 \
    clearerr(stdin);
#endif

BFX         bfx;
char        stdout_buffer[BUFSIZ];
static char path_buffer[PATH_LENGTH];

#ifndef WIN32
static FILE* capture_file = NULL; //!< Receives stdout while it is redirected
static int   saved_stdout = -1; //!< Duplicate of the original stdout

/**
 * @brief Restores stdout and copies what was written to it into stdout_buffer.
 */
static void restore_stdout(void) {
    if (!capture_file) {
        return;
    }

    fflush(stdout);
    dup2(saved_stdout, STDOUT_FILENO);
    close(saved_stdout);

    rewind(capture_file);
    size_t len         = fread(stdout_buffer, 1, sizeof(stdout_buffer) - 1, capture_file);
    stdout_buffer[len] = '\0';
    fclose(capture_file);
    capture_file = NULL;
}

/**
 * @brief Prints the output of a test which failed before it could restore stdout.
 *
 * A failed assertion jumps past RESTORE_STDOUT, which would otherwise leave
 * the Unity report in the capture file.
 */
static void replay_stdout(void) {
    if (capture_file) {
        restore_stdout();
        fputs(stdout_buffer, stdout);
    }
}

/**
 * @brief Redirects stdout to a temporary file.
 */
static void redirect_stdout(void) {
    static bool registered = false;
    if (!registered) {
        atexit(replay_stdout);
        registered = true;
    }

    replay_stdout();
    fflush(stdout);
    saved_stdout = dup(STDOUT_FILENO);
    capture_file = tmpfile();
    dup2(fileno(capture_file), STDOUT_FILENO);
}
#endif

void initialize(const char*);

void initialize(const char* program_str) {
    size_t program_len = strlen(program_str);

    // The library may free or reallocate these, so they must be heap allocations
    free(bfx.program);
    free(bfx.tape);
    free(bfx.loops);
    free(bfx.jumps);
    memset(&bfx, 0, sizeof(bfx));

    bfx.tape         = calloc(BFX_DEFAULT_TAPE_SIZE, sizeof(uint8_t));
    bfx.program      = calloc(BUFFER_LENGTH, sizeof(char));
    bfx.loops        = calloc(BUFFER_LENGTH, sizeof(BFX_Block));
    bfx.tape_size    = BFX_DEFAULT_TAPE_SIZE;
    bfx.program_size = BUFFER_LENGTH;
    bfx.program_len  = program_len;
    bfx.loops_size   = BUFFER_LENGTH;
    memcpy(bfx.program, program_str, program_len);
}

char* get_path(const char* filename) {
    snprintf(path_buffer, sizeof(path_buffer), "%s%s", BFX_EXAMPLES_DIR, filename);
    if (access(path_buffer, F_OK) == 0) {
        return path_buffer;
    }
    return NULL;
}

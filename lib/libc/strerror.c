#include <string.h>
#include <tk/err.h>

const char *tk_strerror(int err) {
    switch (err) {
        case NO_ERROR: return "no error";
        case ERR_GENERIC: return "generic error";
        case ERR_NOT_FOUND: return "not found";
        case ERR_NOT_READY: return "not ready";
        case ERR_NO_MEMORY: return "out of memory";
        case ERR_NOT_VALID: return "not valid";
        case ERR_INVALID_ARGS: return "invalid arguments";
        case ERR_NOT_ENOUGH_BUFFER: return "buffer too small";
        case ERR_OBJECT_DESTROYED: return "object destroyed";
        case ERR_TIMED_OUT: return "timed out";
        case ERR_ALREADY_EXISTS: return "already exists";
        case ERR_NOT_ALLOWED: return "not allowed";
        case ERR_BAD_PATH: return "bad path";
        case ERR_IO: return "i/o error";
        case ERR_NOT_DIR: return "not a directory";
        case ERR_NOT_FILE: return "not a file";
        case ERR_NOT_SUPPORTED: return "not supported";
        case ERR_TOO_BIG: return "too big";
        case ERR_BAD_STATE: return "bad state";
        case ERR_BUSY: return "busy";
        case ERR_OUT_OF_RANGE: return "out of range";
        case ERR_BAD_HANDLE: return "bad handle";
        case ERR_FULL: return "full";
        default: return "unknown error";
    }
}

const char *strerror(int errnum) {
    return tk_strerror(errnum);
}

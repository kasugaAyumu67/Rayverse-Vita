#define _GNU_SOURCE
// On-device debug log, Android only (included from rayverse.c).
//
// Writes rayverse_log.txt to the app's files folder, the one in the README:
//   /sdcard/Android/data/com.rayverse.rayman/files/rayverse_log.txt
// Each run starts a new file; the previous run is kept as rayverse_log_prev.txt.
// A native crash (SIGSEGV, SIGABRT, ...) is written to the same file with the
// program counter of each frame, so it survives even when logcat shows nothing.
//
// The signal handler only uses write(), which is one of the few calls that are safe there.

#include <SDL.h>
#include <SDL_system.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <unwind.h>

static int rv_log_fd = -1;
static const char rv_hex_digits[] = "0123456789abcdef";

static void rv_write_str(const char* s) {
    if (rv_log_fd >= 0) {
        write(rv_log_fd, s, strlen(s));
    }
}

static void rv_write_hex(uintptr_t value) {
    char digits[2 * sizeof(uintptr_t)];
    int n = 0;
    do {
        digits[n++] = rv_hex_digits[value & 15];
        value >>= 4;
    } while (value != 0);
    char out[2 + sizeof(digits) + 1];
    int p = 0;
    out[p++] = '0';
    out[p++] = 'x';
    while (n > 0) {
        out[p++] = digits[--n];
    }
    out[p] = '\0';
    rv_write_str(out);
}

void rv_log(const char* fmt, ...) {
    if (rv_log_fd < 0) {
        return;
    }
    char buf[400];
    char line[440];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n < 0) {
        return;
    }
    if (n > (int)sizeof(buf) - 1) {
        n = (int)sizeof(buf) - 1;
    }
    int len = snprintf(line, sizeof(line), "%8u ms  %.*s\n", (unsigned)SDL_GetTicks(), n, buf);
    if (len > 0) {
        write(rv_log_fd, line, (size_t)len);
    }
}

static _Unwind_Reason_Code rv_backtrace_frame(struct _Unwind_Context* ctx, void* arg) {
    int* count = (int*)arg;
    if (*count >= 48) {
        return _URC_END_OF_STACK;
    }
    uintptr_t pc = (uintptr_t)_Unwind_GetIP(ctx);
    if (pc != 0) {
        rv_write_str("  pc=");
        rv_write_hex(pc);
        Dl_info info;
        if (dladdr((void*)pc, &info) && info.dli_fname) {
            rv_write_str("  lib=");
            rv_write_str(info.dli_fname);
            rv_write_str("  desplazamiento=");
            rv_write_hex(pc - (uintptr_t)info.dli_fbase);
        }
        rv_write_str("\n");
        (*count)++;
    }
    return _URC_NO_REASON;
}

static void rv_signal_handler(int sig, siginfo_t* info, void* context) {
    (void)context;
    rv_write_str("FATAL: señal ");
    rv_write_hex((uintptr_t)sig);
    rv_write_str("  dirección de fallo ");
    rv_write_hex((uintptr_t)info->si_addr);
    rv_write_str("\nPila nativa:\n");
    int count = 0;
    _Unwind_Backtrace(rv_backtrace_frame, &count);
    rv_write_str("FIN DEL REGISTRO\n");
    signal(sig, SIG_DFL);
    raise(sig);
}

void rv_log_init(void) {
    char path[512];
    char previous[512];
    const char* dir = SDL_AndroidGetExternalStoragePath();
    if (!dir) {
        dir = ".";
    }
    snprintf(path, sizeof(path), "%s/rayverse_log.txt", dir);
    snprintf(previous, sizeof(previous), "%s/rayverse_log_prev.txt", dir);
    rename(path, previous);
    rv_log_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (rv_log_fd < 0) {
        SDL_Log("Rayverse: no se pudo abrir el registro %s", path);
        return;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = rv_signal_handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);

    rv_log("Rayverse iniciado. Registro: %s", path);
}

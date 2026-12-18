#include "../include/proclaunch.h"

#ifdef _WIN32

#include <windows.h>
#include <stdlib.h>
#include <string.h>


static int append_arg(char **buf, size_t *len, size_t *cap, const char *arg)
{
    int need_quotes = (*arg == '\0');
    for (const char *p = arg; *p; ++p) {
        if (*p == ' ' || *p == '\t' || *p == '"') { need_quotes = 1; break; }
    }

    size_t extra = strlen(arg) + 8; 
    if (*len + extra + 1 > *cap) {
        size_t ncap = (*cap ? *cap * 2 : 64) + extra;
        char *nb = (char *)realloc(*buf, ncap);
        if (!nb) return -1;
        *buf = nb; *cap = ncap;
    }

    char *out = *buf + *len;

    if (*len > 0) *out++ = ' ';

    if (need_quotes) *out++ = '"';

    size_t bs = 0;
    for (const char *p = arg; *p; ++p) {
        if (*p == '\\') {
            ++bs;
        } else if (*p == '"') {
            
            for (size_t i = 0; i < bs * 2 + 1; ++i) *out++ = '\\';
            *out++ = '"';
            bs = 0;
        } else {
            for (size_t i = 0; i < bs; ++i) *out++ = '\\';
            bs = 0;
            *out++ = *p;
        }
    }
    
    for (size_t i = 0; i < bs * 2; ++i) *out++ = '\\';

    if (need_quotes) *out++ = '"';

    *out = '\0';
    *len = (size_t)(out - *buf);
    return 0;
}

int pl_start(const char *const argv[], pl_process *proc)
{
    if (!argv || !argv[0] || !proc) return -1;

    char *cmd = NULL;
    size_t len = 0, cap = 0;

    for (size_t i = 0; argv[i]; ++i) {
        if (append_arg(&cmd, &len, &cap, argv[i]) != 0) {
            free(cmd);
            return -1;
        }
    }
    if (!cmd) return -1;

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;
    ZeroMemory(&pi, sizeof pi);

    
    BOOL ok = CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0,
                             NULL, NULL, &si, &pi);
    free(cmd);
    if (!ok) return -1;

    CloseHandle(pi.hThread);           
    proc->handle = (intptr_t)pi.hProcess;
    proc->pid = (long)pi.dwProcessId;
    return 0;
}

int pl_wait(pl_process *proc, int *exit_code)
{
    if (!proc || !proc->handle) return -1;
    HANDLE h = (HANDLE)proc->handle;

    DWORD r = WaitForSingleObject(h, INFINITE);
    if (r != WAIT_OBJECT_0) { CloseHandle(h); proc->handle = 0; return -1; }

    DWORD code = 0;
    if (!GetExitCodeProcess(h, &code)) { CloseHandle(h); proc->handle = 0; return -1; }
    CloseHandle(h);
    proc->handle = 0;

    if (exit_code) *exit_code = (int)code;
    return 0;
}

int pl_poll(pl_process *proc, int *exit_code)
{
    if (!proc || !proc->handle) return -1;
    HANDLE h = (HANDLE)proc->handle;

    DWORD r = WaitForSingleObject(h, 0);
    if (r == WAIT_TIMEOUT) return 0;   
    if (r != WAIT_OBJECT_0) { CloseHandle(h); proc->handle = 0; return -1; }

    DWORD code = 0;
    if (!GetExitCodeProcess(h, &code)) { CloseHandle(h); proc->handle = 0; return -1; }
    CloseHandle(h);
    proc->handle = 0;

    if (exit_code) *exit_code = (int)code;
    return 1;
}

#else

#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>
#include <spawn.h>

extern char **environ;

int pl_start(const char *const argv[], pl_process *proc)
{
    if (!argv || !argv[0] || !proc) return -1;

    pid_t pid;
    int rc = posix_spawnp(&pid, argv[0], NULL, NULL,
                          (char *const *)argv, environ);
    if (rc != 0) return -1;   

    proc->pid = (long)pid;
    proc->handle = 0;
    return 0;
}

int pl_wait(pl_process *proc, int *exit_code)
{
    if (!proc || proc->pid <= 0) return -1;

    int status = 0;
    pid_t r;
    do {
        r = waitpid((pid_t)proc->pid, &status, 0);
    } while (r < 0 && errno == EINTR);

    if (r < 0) return -1;
    proc->pid = 0;

    if (exit_code) {
        if (WIFEXITED(status))      *exit_code = WEXITSTATUS(status);
        else if (WIFSIGNALED(status)) *exit_code = 128 + WTERMSIG(status);
        else                        *exit_code = -1;
    }
    return 0;
}

int pl_poll(pl_process *proc, int *exit_code)
{
    if (!proc || proc->pid <= 0) return -1;

    int status = 0;
    pid_t r;
    do {
        r = waitpid((pid_t)proc->pid, &status, WNOHANG);
    } while (r < 0 && errno == EINTR);

    if (r < 0) return -1;
    if (r == 0) return 0;                   

    proc->pid = 0;
    if (exit_code) {
        if (WIFEXITED(status))      *exit_code = WEXITSTATUS(status);
        else if (WIFSIGNALED(status)) *exit_code = 128 + WTERMSIG(status);
        else                        *exit_code = -1;
    }
    return 1;
}

#endif
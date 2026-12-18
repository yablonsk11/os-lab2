#include "../include/proclaunch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
#else
#include <time.h>
static void sleep_ms(int ms)
{
    struct timespec ts;
    ts.tv_sec  = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}
#endif

static int tests_failed = 0;

static void report(const char *name, int ok)
{
    printf("[%s] %s\n", ok ? " OK " : "FAIL", name);
    if (!ok) tests_failed++;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    
    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        sleep_ms(atoi(argv[3]));
        return atoi(argv[2]);
    }

    const char *self = argv[0];

    
    {
        const char *a[] = { self, "--child", "42", "1000", NULL };
        pl_process p;
        int started = (pl_start(a, &p) == 0);
        int iters = 0, done = 0, code = -1;
        if (started) {
            while (iters < 100) {
                int r = pl_poll(&p, &code);
                if (r == 1) { done = 1; break; }
                if (r < 0) break;
                iters++;
                sleep_ms(100);
            }
            if (!done) pl_wait(&p, &code);
        }
        report("1: фон + poll + код 42",
               started && done && iters > 3 && code == 42);
    }

    
    {
        const char *a[] = { self, "--child", "7", "300", NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0) && code == 7;
        report("2: wait + код 7", ok);
    }

    
    {
        
        const char *arg = "hello \"big\" world\\";
        const char *a[] = { self, "--child", "0", "0", arg, NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0) && code == 0;
        report("3: аргумент с пробелами/кавычками", ok);
    }

    
    {
        const char *a[] = { "no_such_program_12345", NULL };
        pl_process p;
        int r = pl_start(a, &p);
        report("4: несуществующая программа -> -1", r == -1);
    }

    
    {
        const char *a[] = { self, "--child", "300", "0", NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
#ifdef _WIN32
        ok = ok && (code == 300);
        report("5: код 300 (Windows)", ok);
#else
        ok = ok && (code == 44);
        report("5: код 300 -> 44 (Linux)", ok);
#endif
    }

    printf("\n%s\n", tests_failed == 0 ? "Все тесты пройдены." : "Есть проваленные тесты.");
    return tests_failed == 0 ? 0 : 1;
}
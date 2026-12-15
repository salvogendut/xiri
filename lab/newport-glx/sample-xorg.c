/* Diagnostic preload for a disposable NetBSD/sgimips Xorg. The caller
 * supplies a new file in a private directory. Read only the drag interval. */
#include <sys/time.h>
#include <sys/types.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

static int output;
static pid_t server;

static void
sample(int signo, siginfo_t *info, void *context)
{
    int saved = errno;
    uint32_t pc = (uint32_t)_UC_MACHINE_PC((ucontext_t *)context);

    (void)signo;
    (void)info;
    if (getpid() == server)
        (void)write(output, &pc, sizeof(pc));
    errno = saved;
}

static void __attribute__((constructor))
start_sampling(void)
{
    const char *path = getenv("XIRI_MAZE_PC_FILE");
    struct sigaction current, action = { .sa_sigaction = sample,
        .sa_flags = SA_SIGINFO | SA_RESTART };
    struct itimerval timer = { {0, 10000}, {0, 10000} }, active;

    if (!path || !getprogname() || strcmp(getprogname(), "Xorg") != 0 ||
        getitimer(ITIMER_PROF, &active) ||
        active.it_value.tv_sec || active.it_value.tv_usec ||
        sigaction(SIGPROF, NULL, &current) || current.sa_handler != SIG_DFL)
        return;
    output = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (output < 0)
        return;
    server = getpid();
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGPROF, &action, NULL) == 0) {
        if (setitimer(ITIMER_PROF, &timer, NULL) == 0)
            return;
        (void)sigaction(SIGPROF, &current, NULL);
    }
    close(output);
}

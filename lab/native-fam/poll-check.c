/* Native libfam regression for cancelling watches during background scans. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <err.h>
#include <errno.h>
#include <fam.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { WATCHES = 48 };
static FAMConnection fc;
static FAMRequest request[WATCHES];
static unsigned seen[WATCHES][FAMEndExist + 1];

static void
collect(enum FAMCodes code, unsigned expected)
{
    struct pollfd fd = { FAMCONNECTION_GETFD(&fc), POLLIN, 0 };
    unsigned total = 0;
    while (total < expected) {
        if (!FAMPending(&fc)) {
            int n = poll(&fd, 1, 6000);
            if (n < 0 && errno == EINTR)
                continue;
            if (n != 1 || !(fd.revents & POLLIN))
                errx(1, "got %u of %u events of type %d", total, expected, code);
        }
        FAMEvent ev;
        if (FAMNextEvent(&fc, &ev) < 0)
            errx(1, "FAMNextEvent failed");
        unsigned i;
        for (i = 0; i < WATCHES; i++)
            if (ev.fr.reqnum == request[i].reqnum)
                break;
        if (i == WATCHES)
            errx(1, "unknown watch %d", ev.fr.reqnum);
        if (ev.code == code) {
            if (++seen[i][code] != 1)
                errx(1, "duplicate event %d on %u", code, i);
            if ((code == FAMCreated || code == FAMDeleted) &&
                (!(i & 1) || strcmp(ev.filename, "marker")))
                errx(1, "unexpected file event on %u", i);
            ++total;
        }
    }
}

int
main(void)
{
    char root[] = "/var/tmp/fam-watch.XXXXXX", path[PATH_MAX];
    alarm(45);
    if (!mkdtemp(root) || chdir(root))
        err(1, "create test directory");
    if (FAMOpen(&fc))
        errx(1, "FAMOpen failed");
    for (unsigned i = 0; i < WATCHES; ++i) {
        snprintf(path, sizeof(path), "%s/%u", root, i);
        if (mkdir(path, 0700) || FAMMonitorDirectory(&fc, path, &request[i], NULL))
            err(1, "watch %s", path);
    }
    collect(FAMEndExist, WATCHES);
    /* Unsubscribe over several timer intervals. The remaining subscriptions
     * must receive both events. */
    for (unsigned i = 0; i < WATCHES; i += 2) {
        if (FAMCancelMonitor(&fc, &request[i]))
            errx(1, "cancel %u", i);
        usleep(65000);
    }
    collect(FAMAcknowledge, WATCHES / 2);
    for (unsigned i = 1; i < WATCHES; i += 2) {
        snprintf(path, sizeof(path), "%u/marker", i);
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0 || close(fd))
            err(1, "create %s", path);
    }
    collect(FAMCreated, WATCHES / 2);
    for (unsigned i = 1; i < WATCHES; i += 2) {
        snprintf(path, sizeof(path), "%u/marker", i);
        if (unlink(path))
            err(1, "unlink %s", path);
    }
    collect(FAMDeleted, WATCHES / 2);
    if (FAMClose(&fc))
        errx(1, "FAMClose failed");
    for (unsigned i = 0; i < WATCHES; ++i) {
        snprintf(path, sizeof(path), "%u", i);
        if (rmdir(path))
            err(1, "rmdir %s", path);
    }
    if (chdir("/") || rmdir(root))
        err(1, "remove test directory");
    puts("FAM_WATCH_PASS opened=48 cancelled=24 created=24 deleted=24");
    return 0;
}

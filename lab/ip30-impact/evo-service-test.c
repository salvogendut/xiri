/* Host-side test of the SGI server's EVO dispatcher. No capture device,
 * vendor libraries, or guest are required for these request sequences. */
#include <assert.h>
#include "videod-capture.h"

typedef video_word word;
enum { BOARD = 5, FIRST = 12, OTHER = 17 };
enum {
    INIT = 0x7664000a, MASK = 0x6d670013, EVENTS = 0x6d670014,
    START = 0x6d670028, SETUP = 0x6d670029, END_CHANNEL = 0x6d67002a
};

static int starts, stops, error, sessions;
static int current_client = FIRST;

int setoserror(int e) { return error = e; }
int getpid(void) { return 73; }
int getpgrp(void) { return sessions ? 73 : 72; }
int setsid(void) { ++sessions; return 73; }

int
_ioctl(int fd, unsigned long op, void *arg)
{
    (void)arg;
    return fd == BOARD && op == INIT ? 0 : -1;
}

int
evo_start(int fd, int owner, word width, const word *args, peer_request attach)
{
    assert(fd == BOARD && owner == current_client);
    assert(width == 640 && args && !attach);
    ++starts;
    return 0;
}

int
capture_stop(int fd, int owner, word channel)
{
    assert(fd == BOARD && owner == current_client && channel == 0);
    ++stops;
    return 0;
}

int
evo_frame(int fd, word *events)
{
    assert(fd == BOARD);
    events[0] = 0x2000;
    events[5] = 43;
    return 0;
}

int
main(void)
{
    word a[19] = { [0] = 1, [16] = 2, [17] = 640, [18] = 486 };
    word event[6] = { 0x2000, 0, 1, 0, 0, 0 };

    assert(evo_request(BOARD, FIRST, SETUP, a, 0) < 0);
    assert(evo_request(OTHER, FIRST, INIT, a, 0) < 0);
    assert(evo_request(BOARD, -1, INIT, a, 0) == 0 && sessions == 1);
    assert(evo_request(OTHER, FIRST, SETUP, a, 0) < 0);
    assert(evo_request(BOARD, FIRST, SETUP, a, 0) == 0);
    assert(evo_request(BOARD, FIRST, START, a, 0) < 0);
    a[1] = 1;
    assert(evo_request(BOARD, OTHER, SETUP, a, 0) < 0 && error == 13);
    a[18] = 480;
    assert(evo_request(BOARD, FIRST, SETUP, a, 0) < 0);
    a[18] = 486;
    assert(evo_request(BOARD, FIRST, SETUP, a, 0) == 0);
    /* The worker may start after the dispatcher moved to a new request.
     * The owner recorded for SETUP must still identify the first socket. */
    assert(evo_request(BOARD, -1, START, a, 0) == 0 && starts == 1);
    assert(evo_request(BOARD, FIRST, MASK, event, 0) == 0);
    assert(evo_request(BOARD, -1, EVENTS, event, 0) == 0);
    assert(event[0] == 0x2000 && event[2] == 1 && event[4] == 13U << 24 &&
        event[5] == 43);
    event[2] = 0;
    assert(evo_request(BOARD, -1, EVENTS, event, 0) < 0);
    a[1] = 0;
    assert(evo_request(BOARD, OTHER, END_CHANNEL, a, 0) < 0 && stops == 0);
    evo_closed(OTHER);
    assert(evo_request(BOARD, FIRST, END_CHANNEL, a, 0) == 0 && stops == 1);
    a[1] = 1;
    assert(evo_request(BOARD, FIRST, END_CHANNEL, a, 0) == 0);
    assert(evo_request(BOARD, OTHER, SETUP, a, 0) == 0);
    evo_closed(OTHER);
    assert(evo_request(BOARD, FIRST, SETUP, a, 0) == 0);
    assert(evo_request(BOARD, FIRST, START, a, 0) < 0 && starts == 1);
    evo_closed(BOARD);
    assert(evo_request(BOARD, FIRST, SETUP, a, 0) < 0);
    return 0;
}

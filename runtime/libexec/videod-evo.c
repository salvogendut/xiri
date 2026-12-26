/*
 * The n32 Personal Video plug-in configures two VGI1 channels, then asks
 * the board to fill its DM pool. Let video(4) perform the actual capture.
 * Only the service running the measured SGI board module loads this code.
 */
#include "videod-capture.h"

typedef video_word word;
extern int _ioctl(int, unsigned long, void *), setoserror(int);
extern int getpgrp(void), getpid(void), setsid(void);
static int board = -1, owner = -1;
static word event_mask, widths[2];

static int
fail(int error)
{
    setoserror(error);
    return -1;
}

void
evo_closed(int fd)
{
    if (fd == board || fd == owner) {
        owner = -1;
        widths[0] = widths[1] = 0;
    }
    if (fd == board) {
        board = -1;
        event_mask = 0;
    }
}

int
evo_request(int fd, int peer, word cmd, word *arg, peer_request attach)
{
    if (cmd == 0x7664000a) {
        if (_ioctl(fd, cmd, arg) < 0)
            return -1;
        /* Leave the boot console session before the serial login
         * changes hands. A hangup makes videod reopen the active board. */
        if (board < 0 && getpgrp() != getpid() && setsid() < 0)
            return -1;
        board = fd;
        return 0;
    }
    if (fd < 0 || fd != board)
        return _ioctl(fd, cmd, arg);
    if (!arg)
        return fail(22);
    switch (cmd) {
    case 0x6d670013: /* device event mask */
        event_mask = arg[0];
        return 0;
    case 0x6d670014: /* acknowledge a completed capture */
        if (!arg[2] || arg[2] > 1024)
            return fail(22);
        if (evo_frame(fd, arg) < 0)
            return -1;
        arg[0] &= event_mask;
        arg[1] = 0;
        arg[2] = arg[0] ? 1 : 0;
        if (arg[2]) {
            arg[3] = 0;
            arg[4] = 13U << 24;
        }
        return 0;
    case 0x6d670029: /* evo_vgi1_setup_args, VL RGB and ABGR */
        if (arg[0] != 1 || arg[1] > 1 || (arg[16] != 1 && arg[16] != 2) ||
            (arg[17] != 640 && arg[17] != 720) || arg[18] != 486)
            return fail(122);
        /* Setup runs in the VL request handler. The subsequent DMA
         * runs in an sproc after the server can dispatch another client.
         * Keep both handles bound to the original local socket. */
        if (peer < 0 || (owner >= 0 && owner != peer))
            return fail(13);
        owner = peer;
        widths[arg[1]] = arg[17];
        return 0;
    case 0x6d670028: /* evo_vgi1_dma_args */
        if (!widths[0] || widths[0] != widths[1])
            return fail(22);
        return evo_start(fd, owner, widths[0], arg, attach);
    case 0x6d67002a: /* end the channel pair, including partial setup */
        if (arg[0] != 1 || arg[1] > 1)
            return fail(22);
        if (owner >= 0 && peer >= 0 && peer != owner)
            return fail(13);
        if (arg[1] == 0)
            capture_stop(fd, owner, 0);
        widths[arg[1]] = 0;
        if (!widths[0] && !widths[1])
            owner = -1;
        return 0;

    /* NTSC preset initialization. The preconfigured input already feeds
     * the scaler. Conversion is done when publishing UYVY, and the unused
     * output stays blank. No user-supplied register writes reach hardware. */
    case 0x6d670003: /* scaler */
    case 0x6d670007: /* colour converter */
    case 0x6d670018: /* colour tables */
    case 0x6d67000a: /* board initialization */
    case 0x6d67000c: case 0x6d67000d: case 0x6d67001a: /* output */
    case 0x6d67000f: case 0x6d670010: case 0x6d670012: /* decoder */
    case 0x6d67001f: case 0x6d670020: /* routing */
    case 0x6d670023: /* timing */
        return 0;
    default:
        return fail(122);
    }
}

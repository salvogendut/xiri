/* SGI's VINO plug-in waits for its board descriptor, then reads an event.
 * Arm the registered drain and wait for native frame completion on its board.
 * Publish the SGI event only after the actual image is in the user's queue. */
#include "videod-capture.h"

typedef video_word word;
struct timeval32 { int sec, usec; };
struct poll_record { int fd; short events, revents; };
extern int _open(const char *, int, ...), _close(int), _read(int, void *, unsigned);
extern int _ioctl(int, unsigned long, void *), _poll(struct poll_record *, unsigned, int);
extern void *_mmap(void *, unsigned, int, int, int, long);
extern int _munmap(void *, unsigned), fcntl(int, int, ...), setoserror(int), oserror(void);
extern int syssgi(int, ...), pipe(int [2]);
extern void *malloc(unsigned);
extern void free(void *);

enum {
    WIDTH = 640, HEIGHT = 480, NATIVE_BYTES = WIDTH * HEIGHT * 2,
    ATTACH_POOL = 0x64660002, ATTACH_FIFO = 0x64660202,
    ALLOC = 0x64660101, RELEASE = 0x64660103, MAP_BLOCK = 0x64660104,
    ENQUEUE = 0x64660204, EVENTS = 0x7669000a, WATCH_CAPTURE = 0x78760001, FRAME_READY = 0x40
};
struct transfer {
    int control, client, camera, pool, fifo;
    word limit, delivered, height;
    int watching, completion[2];
    unsigned char *pixels;
};
static struct transfer active = { .control = -1, .client = -1, .camera = -1, .pool = -1, .fifo = -1, .completion = { -1, -1 } };

static int
fail(int error)
{
    setoserror(error);
    return -1;
}

static void
stop_camera(struct transfer *t)
{
    if (t->completion[1] >= 0) {
        _close(t->completion[1]);
        t->completion[1] = -1;
    }
    if (t->watching) {
        int drain = -1;
        _ioctl(t->control, WATCH_CAPTURE, &drain);
        t->watching = 0;
    }
    if (t->camera >= 0) {
        _close(t->camera);
        t->camera = -1;
    }
}

static void
release_transfer(struct transfer *t)
{
    stop_camera(t);
    if (t->completion[0] >= 0)
        _close(t->completion[0]);
    if (t->pool >= 0)
        _close(t->pool);
    if (t->fifo >= 0)
        _close(t->fifo);
    free(t->pixels);
    *t = (struct transfer){ .control = -1, .client = -1, .camera = -1, .pool = -1, .fifo = -1, .completion = { -1, -1 } };
}

static int
private_open(const char *path, int flags)
{
    int fd = _open(path, flags);
    if (fd >= 0 && fcntl(fd, 2, 1) < 0) {
        int error = oserror();
        _close(fd);
        return fail(error);
    }
    return fd;
}

int
capture_start(int control, int client, const word *args, peer_request attach)
{
    struct transfer t = { .control = control, .client = client, .camera = -1, .pool = -1, .fifo = -1, .completion = { -1, -1 } };
    word params[14] = { 0 }, queue[10] = { 0 }, board[2];
    if (client < 0)
        return fail(13);
    if (active.control >= 0)
        return fail(16);
    if (_ioctl(control, EVENTS, board) < 0)
        return -1;
    if (!(board[0] & FRAME_READY))
        return fail(122);
    /* Digital NTSC stills use all 480 lines. Video In requests the
     * active field pair, 476 lines with the same width and packing. */
    t.limit = args[9];
    t.height = t.limit ? HEIGHT : 476;
    if (args[0] != 0 || args[1] != 0 ||
        args[10] != WIDTH * t.height * 4 || args[16] != WIDTH - 1 ||
        args[17] != WIDTH * 4 || args[22] != 0x200)
        return fail(122);
    params[6] = args[24];
    queue[0] = args[23];
    t.pool = private_open("/dev/dms", 2);
    t.fifo = private_open("/dev/dms", 2);
    if (t.pool < 0 || t.fifo < 0 ||
        attach(t.pool, ATTACH_POOL, (word)params) < 0 ||
        attach(t.fifo, ATTACH_FIFO, (word)queue) < 0)
        goto error;
    if (params[1] < args[10] || queue[2] < 128 || queue[2] > 264) {
        setoserror(22);
        goto error;
    }
    t.pixels = malloc(NATIVE_BYTES);
    if (!t.pixels) {
        setoserror(12);
        goto error;
    }
    if (pipe(t.completion) < 0 ||
        fcntl(t.completion[0], 2, 1) < 0 || fcntl(t.completion[1], 2, 1) < 0)
        goto error;
    t.camera = private_open("/dev/video0", 0x80); /* O_NONBLOCK */
    if (t.camera < 0)
        goto error;
    int drain = args[1];
    if (_ioctl(control, WATCH_CAPTURE, &drain) < 0)
        goto error;
    t.watching = 1;
    struct poll_record p = { t.camera, 1, 0 };
    if (_poll(&p, 1, 0) < 0)
        goto error;
    if (p.revents & (8 | 16 | 32)) {
        setoserror(5);
        goto error;
    }
    active = t;
    return 0;
error: {
    int error = oserror();
    release_transfer(&t);
    return fail(error);
}
}

static unsigned
component(int x)
{
    return x < 0 ? 0 : x > 255 ? 255 : (unsigned)x;
}

/* BT.601 studio-range UYVY, two neighbouring pixels per chroma sample. */
static void
convert(const unsigned char *src, word *dst, unsigned pixels)
{
    for (unsigned i = 0; i < pixels; i += 2, src += 4) {
        int u = src[0] - 128, v = src[2] - 128;
        int red = 409*v + 128, green = -100*u - 208*v + 128, blue = 516*u + 128;
        for (unsigned j = 0; j < 2; j++) {
            int y = 298 * (src[1 + 2*j] - 16);
            *dst++ = 0xff000000U | (component((y + blue) >> 8) << 16) |
                (component((y + green) >> 8) << 8) | component((y + red) >> 8);
        }
    }
}

/* Return one after publishing a frame, zero for temporary backpressure. */
static int
publish(struct transfer *t)
{
    word block[16] = { 0 }, select_block[2], record[(128+264)/4] = { 0 };
    unsigned length = t->height * WIDTH * 4;
    struct timeval32 tv;
    unsigned long long ust;
    int count = _read(t->camera, t->pixels, NATIVE_BYTES);
    if (count < 0 && oserror() == 11)
        return 0;
    if (count != NATIVE_BYTES)
        return count < 0 ? -1 : fail(5);
    if (syssgi(130, &ust, &tv) < 0)
        return -1;
    if (_ioctl(t->pool, ALLOC, block) < 0)
        return oserror() == 11 ? 0 : -1;
    int result = -1;
    select_block[0] = block[0];
    select_block[1] = 1;
    if (_ioctl(t->pool, MAP_BLOCK, select_block) == 0) {
        void *map = _mmap(0, length, 3, 1, t->pool, 0);
        if (map != (void *)-1) {
            convert(t->pixels + (HEIGHT - t->height) * WIDTH * 2,
                map, WIDTH * t->height);
            result = _munmap(map, length);
        }
    }
    if (result == 0) {
        const word seq = t->delivered + 1;
        /* SGI FIFO record: a 128-byte header identifies the block and the
         * final sample. The payload pairs the wall and media timestamps with
         * the sample sequence. All words use the guest's big-endian order. */
        record[1] = 2;
        record[3] = 1;
        record[4] = block[0];
        record[6] = record[38] = (word)(ust >> 32);
        record[7] = record[39] = (word)ust;
        record[9] = t->limit && seq == t->limit ? 0x8001 : 1;
        record[10] = 128;
        record[32] = 0x00100002;
        record[33] = (word)tv.sec;
        record[34] = (word)tv.usec;
        record[36] = seq >> 16;
        record[37] = (seq << 16) | 2;
        result = _ioctl(t->fifo, ENQUEUE, record);
    }
    int error = oserror();
    if (_ioctl(t->pool, RELEASE, (void *)block[0]) < 0)
        return -1;
    if (result < 0)
        return error == 16 ? 0 : fail(error);
    ++t->delivered;
    return 1;
}

int
capture_events(int fd, word *events)
{
    if (_ioctl(fd, EVENTS, events) < 0)
        return -1;
    if (fd != active.control || active.camera < 0 || !(events[1] & FRAME_READY))
        return 0;
    events[1] &= ~FRAME_READY;
    /* The vendor client can fold several VL notifications into one while it
     * writes the previous image. Keep finite captures in step with dequeue.
     * The last dequeue also completes the worker's transfer. */
    if (active.delivered) {
        struct poll_record fifo = { active.fifo, 1, 0 };
        int ready = _poll(&fifo, 1, 0);
        if (ready < 0)
            return -1;
        if (fifo.revents & (8 | 16 | 32))
            return fail(5);
        if (fifo.revents & 1)
            return 0;
        if (active.limit && active.delivered == active.limit) {
            stop_camera(&active);
            return 0;
        }
    }
    struct poll_record p = { active.camera, 1, 0 };
    int ready = _poll(&p, 1, 0);
    if (ready <= 0)
        return ready;
    int done = publish(&active);
    if (done < 0) {
        int error = oserror();
        stop_camera(&active);
        return fail(error);
    }
    if (done)
        events[1] |= events[0] & FRAME_READY;
    return 0;
}

/* The vendor's shared-process worker enters this call after START. Original
 * IRIX returns after the final frame or an explicit transfer cancellation. */
int
capture_wait(int control)
{
    char byte;
    if (active.control != control)
        return fail(22);
    /* The original server calls this synchronously for a continuous path.
     * Returning permits its own event loop to deliver the first frame. */
    if (!active.limit)
        return 0;
    int fd = fcntl(active.completion[0], 0, 0); /* F_DUPFD */
    if (fd < 0)
        return -1;
    int result = _read(fd, &byte, 1);
    int error = oserror();
    _close(fd);
    return result < 0 ? fail(error) : 0;
}

int
capture_stop(int control, int client)
{
    if (active.control != control)
        return fail(22);
    if (client >= 0 && client != active.client)
        return fail(13);
    release_transfer(&active);
    return 0;
}

void
capture_closed(int fd)
{
    if (active.control >= 0 && (fd == active.control || fd == active.client))
        release_transfer(&active);
}

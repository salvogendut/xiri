/* SGI's capture plug-in waits for its board descriptor, then reads an event.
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


enum {
    WIDTH = 640, HEIGHT = 480,
    EVO_WATCH = 0x78650001, EVO_READY = 0x78650002, EVO_FORMAT = 0x78650003,
    ATTACH_POOL = 0x64660002, ATTACH_FIFO = 0x64660202,
    ALLOC = 0x64660101, RELEASE = 0x64660103, MAP_BLOCK = 0x64660104,
    ENQUEUE = 0x64660204, SET_MASK = 0x76690009, EVENTS = 0x7669000a, WATCH_CAPTURE = 0x78760001, FRAME_READY = 0x40
};
struct transfer {
    int control, client, pool, fifo;
    word limit, delivered, width, height, bytes_per_pixel;
    int running, completion[2], evo;
};
#define EMPTY_TRANSFER { .control = -1, .client = -1, .pool = -1, .fifo = -1, .completion = { -1, -1 } }
/* evo.so runs DMA from an sproc sharing the server address space. The
 * worker cannot extend the parent heap. One board owns the input buffer. */
static unsigned char pixels[720 * 486 * 2];
static struct transfer paths[2] = { EMPTY_TRANSFER, EMPTY_TRANSFER };
static struct {
    int control, camera;
    word mask, width, height;
} source = { .control = -1, .camera = -1 };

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
    if (!t->running)
        return;
    t->running = 0;
    int drain = -1;
    for (unsigned i = 0; i < 2; i++)
        if (paths[i].running)
            drain = i;
    if (t->evo) {
        word disable = 0;
        _ioctl(source.control, EVO_WATCH, &disable);
    } else {
        _ioctl(source.control, WATCH_CAPTURE, &drain);
        if (drain < 0)
            _ioctl(source.control, SET_MASK, &source.mask);
    }
    if (drain < 0) {
        _close(source.camera);
        source.camera = source.control = -1;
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
    *t = (struct transfer)EMPTY_TRANSFER;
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

static int begin(struct transfer, unsigned, word, word, peer_request);

int
capture_start(int control, int client, const word *args, peer_request attach)
{
    struct transfer t = EMPTY_TRANSFER;
    unsigned channel = args[0];
    if (client < 0)
        return fail(13);
    if (channel >= 2 || args[1] != 0 || args[16] != WIDTH - 1 || args[22] != 0x200)
        return fail(122);
    if (paths[channel].control >= 0 || (source.camera >= 0 && source.control != control))
        return fail(16);
    t.control = control;
    t.client = client;
    t.limit = args[9];
    t.bytes_per_pixel = args[12] == 0 ? 4 : 2;
    if (args[12] != 0 && args[12] != 2)
        return fail(122);
    t.width = args[17] / t.bytes_per_pixel;
    if (t.width == WIDTH && t.bytes_per_pixel == 4)
        t.height = t.limit ? HEIGHT : 476;
    else if (t.width == WIDTH / 2)
        t.height = HEIGHT / 2;
    else
        return fail(122);
    if (args[17] != t.width * t.bytes_per_pixel || args[10] != args[17] * t.height)
        return fail(122);
    return begin(t, channel, args[24], args[23], attach);
}

/* Both VGI1 channels are programmed for one interleaved NTSC capture.
 * The EVO DMA request names the registered FIFO, pool and transfer count. */
int
evo_start(int control, int client, word width, const word *args, peer_request attach)
{
    struct transfer t = EMPTY_TRANSFER;
    if (client < 0)
        return fail(13);
    if (args[0] || args[3] || args[4] || args[5] || args[7] ||
        (width != 640 && width != 720))
        return fail(122);
    if (source.camera >= 0 || paths[0].control >= 0)
        return fail(16);
    t.evo = 1;
    t.client = client;
    t.control = control;
    t.width = width;
    t.height = 486;
    t.bytes_per_pixel = 4;
    t.limit = args[6];
    /* video(4) owns the ongoing DMA. Hand completion to the VL event
     * loop, which publishes the frames and services the stop request. */
    return begin(t, 0, args[2], args[1], attach);
}

static int
begin(struct transfer t, unsigned channel, word pool, word fifo, peer_request attach)
{
    word params[14] = { 0 }, queue[10] = { 0 }, board[2] = { 0 };
    int control = t.control;
    params[6] = pool;
    queue[0] = fifo;
    t.pool = private_open("/dev/dms", 2);
    t.fifo = private_open("/dev/dms", 2);
    if (t.pool < 0 || t.fifo < 0 ||
        attach(t.client, t.pool, ATTACH_POOL, (word)params) < 0 ||
        attach(t.client, t.fifo, ATTACH_FIFO, (word)queue) < 0)
        goto error;
    if (params[1] < t.width * t.height * t.bytes_per_pixel || queue[2] < 128 || queue[2] > 264) {
        setoserror(22);
        goto error;
    }
    if (!t.evo && (pipe(t.completion) < 0 ||
        fcntl(t.completion[0], 2, 1) < 0 || fcntl(t.completion[1], 2, 1) < 0))
        goto error;
    if (source.camera < 0) {
        if (!t.evo && _ioctl(control, EVENTS, board) < 0)
            goto error;
        source.width = t.evo ? t.width : WIDTH;
        source.height = t.evo ? t.height : HEIGHT;
        source.camera = private_open("/dev/video0", t.evo ? 0x82 : 0x80);
        if (source.camera < 0)
            goto error;
        source.control = control;
        source.mask = board[0];
        t.running = 1;
        word mask = source.mask | FRAME_READY;
        int drain = channel;
        if (t.evo) {
            word enable = 1;
            if (_ioctl(source.camera, EVO_FORMAT, &t.width) < 0 ||
                _ioctl(control, EVO_WATCH, &enable) < 0)
                goto error;
        } else if (_ioctl(control, SET_MASK, &mask) < 0 ||
            _ioctl(control, WATCH_CAPTURE, &drain) < 0) {
            goto error;
        }
        struct poll_record p = { source.camera, 1, 0 };
        if (_poll(&p, 1, 0) < 0)
            goto error;
        if (p.revents & (8 | 16 | 32)) {
            setoserror(5);
            goto error;
        }
    }
    t.running = 1;
    paths[channel] = t;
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
convert(const unsigned char *src, word *dst, unsigned pixels, unsigned step)
{
    for (unsigned i = 0; i < pixels; i += 2, src += 4) {
        int u = src[0] - 128, v = src[2] - 128;
        int red = 409*v + 128, green = -100*u - 208*v + 128, blue = 516*u + 128;
        for (unsigned j = 0; j < 2; j += step) {
            int y = 298 * (src[1 + 2*j] - 16);
            *dst++ = 0xff000000U | (component((y + blue) >> 8) << 16) |
                (component((y + green) >> 8) << 8) | component((y + red) >> 8);
        }
    }
}

/* Return one after publishing a frame, zero for temporary backpressure. */
static int
publish(struct transfer *t, unsigned long long ust, struct timeval32 tv)
{
    word block[16] = { 0 }, select_block[2], record[(128+264)/4] = { 0 };
    unsigned length = t->height * t->width * t->bytes_per_pixel;
    if (_ioctl(t->pool, ALLOC, block) < 0)
        return oserror() == 11 ? 0 : -1;
    int result = -1;
    select_block[0] = block[0];
    select_block[1] = 1;
    if (_ioctl(t->pool, MAP_BLOCK, select_block) == 0) {
        void *map = _mmap(0, length, 3, 1, t->pool, 0);
        if (map != (void *)-1) {
            unsigned step = source.width / t->width;
            unsigned first = source.height - t->height * step;
            for (unsigned y = 0; y < t->height; y++) {
                const unsigned char *row = pixels + (first + y * step) * source.width * 2;
                if (t->bytes_per_pixel == 4) {
                    convert(row, (word *)map + y * t->width, source.width, step);
                } else {
                    unsigned char *dst = (unsigned char *)map + y * t->width * 2;
                    /* UYVY pairs retain the first pixel's chroma. */
                    for (unsigned x = 0; x < WIDTH; x += 4, dst += 4, row += 8) {
                        dst[0] = row[0]; dst[1] = row[1];
                        dst[2] = row[2]; dst[3] = row[5];
                    }
                }
            }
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
capture_mask(int fd, word *mask)
{
    if (fd != source.control)
        return _ioctl(fd, SET_MASK, mask);
    word internal = *mask | FRAME_READY;
    if (_ioctl(fd, SET_MASK, &internal) < 0)
        return -1;
    source.mask = *mask;
    return 0;
}

static int publish_ready(word *, word);

int
capture_events(int fd, word *events)
{
    if (_ioctl(fd, EVENTS, events) < 0)
        return -1;
    if (fd != source.control)
        return 0;
    int ready = events[1] & FRAME_READY;
    events[0] = source.mask;
    events[1] &= source.mask & ~FRAME_READY;
    if (!ready)
        return 0;
    return publish_ready(&events[1], events[0]);
}

int
evo_frame(int fd, word *events)
{
    word ready, published = 0;
    *events = 0;
    if (_ioctl(fd, EVO_READY, &ready) < 0)
        return -1;
    if (ready && fd == source.control) {
        if (publish_ready(&published, FRAME_READY) < 0)
            return -1;
        if (published) {
            *events = 0x2000;
            events[5] = paths[0].delivered;
        }
    }
    return 0;
}

static int
publish_ready(word *published, word mask)
{
    int bytes = (int)(source.width * source.height * 2);
    int count = _read(source.camera, pixels, bytes);
    if (count < 0 && oserror() == 11)
        return 0;
    if (count != bytes)
        return count < 0 ? -1 : fail(5);
    unsigned long long ust;
    struct timeval32 tv;
    if (syssgi(130, &ust, &tv) < 0)
        return -1;
    for (unsigned channel = 0; channel < 2; channel++) {
        struct transfer *t = &paths[channel];
        if (!t->running)
            continue;
        if (t->delivered) {
            struct poll_record fifo = { t->fifo, 1, 0 };
            if (_poll(&fifo, 1, 0) < 0)
                return -1;
            if (fifo.revents & (8 | 16 | 32))
                return fail(5);
            if (fifo.revents & 1)
                continue;
            if (t->limit && t->delivered == t->limit) {
                stop_camera(t);
                continue;
            }
        }
        int done = publish(t, ust, tv);
        if (done < 0) {
            int error = oserror();
            stop_camera(t);
            return fail(error);
        }
        if (done)
            *published |= mask & (FRAME_READY << channel);
    }
    return 0;
}

/* The vendor's shared-process worker enters this call after START. Original
 * IRIX returns after the final frame or an explicit transfer cancellation. */
int
capture_wait(int control, const word *args)
{
    char byte;
    if (args[0] >= 2 || paths[args[0]].control != control || paths[args[0]].evo)
        return fail(22);
    /* The original server calls this synchronously for a continuous path.
     * Returning permits its own event loop to deliver the first frame. */
    if (!paths[args[0]].limit)
        return 0;
    int fd = fcntl(paths[args[0]].completion[0], 0, 0); /* F_DUPFD */
    if (fd < 0)
        return -1;
    int result = _read(fd, &byte, 1);
    int error = oserror();
    _close(fd);
    return result < 0 ? fail(error) : 0;
}

int
capture_stop(int control, int client, word channel)
{
    if (channel >= 2 || paths[channel].control != control)
        return fail(22);
    if (client >= 0 && client != paths[channel].client)
        return fail(13);
    release_transfer(&paths[channel]);
    return 0;
}

void
capture_closed(int fd)
{
    for (unsigned i = 0; i < 2; i++)
        if (paths[i].control >= 0 && (fd == paths[i].control || fd == paths[i].client))
            release_transfer(&paths[i]);
}

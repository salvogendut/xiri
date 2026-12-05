/* A 640x480 RGBA buffer shared by two SGI DMS descriptors. */
typedef unsigned int word;
struct reply { word value, second, error; };
extern void probe_call(word, const word *, struct reply *);
extern int trap3(int, long, long, long);

enum {
    OPEN = 1005, CLOSE = 1006, IOCTL = 1054, MMAP = 1134, MUNMAP = 1135,
    SYSMP = 1056, MP_PGSIZE = 14,
    CREATE = 0x64660001, ATTACH = 0x64660002, SELECT_POOL = 0x64660006,
    ADD_POLL = 0x64660302, DEL_POLL = 0x64660303, ALLOC = 0x64660101,
    ATTACH_BLOCK = 0x64660102, RELEASE = 0x64660103, SELECT_BLOCK = 0x64660104
};
enum { FRAME = 640 * 480 * 4 };

static int
open_dms(void)
{
    return trap3(OPEN, (long)"/dev/dms", 2, 0);
}

static int
request(int fd, word cmd, void *arg)
{
    return trap3(IOCTL, fd, cmd, (long)arg);
}

/* Keep a pool live until the shell supplies a byte. A second login can
 * then verify the access check with the printed ID and a fresh descriptor. */
int
hold_dm_pool(void)
{
    word pool[14] = { 1, 8192, 4096, 1 };
    char digit[12], input;
    unsigned i = sizeof(digit), id;
    int fd = open_dms();

    if (fd < 0 || request(fd, CREATE, pool))
        return 41;
    digit[--i] = '\n';
    id = pool[6];
    do {
        digit[--i] = '0' + id % 10;
        id /= 10;
    } while (id);
    if (trap3(1004, 1, (long)(digit + i), sizeof(digit) - i) < 0 ||
        trap3(1003, 0, (long)&input, 1) != 1)
        return 42;
    return trap3(CLOSE, fd, 0, 0) ? 43 : 0;
}

int
check_dm_owner(const char *id, int expect_denial)
{
    word pool[14] = { 0 };
    int fd = open_dms();

    if (*id == 0 || fd < 0)
        return 44;
    for (; *id; id++) {
        if (*id < '0' || *id > '9' || pool[6] > 3276)
            return 45;
        pool[6] = 10 * pool[6] + *id - '0';
    }
    int result = request(fd, ATTACH, pool);
    trap3(CLOSE, fd, 0, 0);
    return result == (expect_denial ? -22 : 0) ? 0 : 46;
}

static volatile unsigned char *
map_memory(int fd, word select, word id, word length)
{
    word selection[2] = { id, 1 };
    word args[6] = { 0, length, 3, 1, (word)fd, 0 };
    struct reply r;

    if (request(fd, select, selection))
        return 0;
    probe_call(MMAP, args, &r);
    return r.error ? 0 : (volatile unsigned char *)r.value;
}

static int
ready(int fd, short events)
{
    struct { int fd; short events, revents; } p = { fd, events, 0 };
    int result = trap3(1087, (long)&p, 1, 0);
    return result == 1 && p.revents == events ? 1 : result == 0 ? 0 : -1;
}

/* Xt waits for both the VINO FIFO and other inputs through select(). */
static int
selected(int consumer, int watcher, int queued)
{
    if ((unsigned)consumer >= 32 || (unsigned)watcher >= 32)
        return 0;
    word both = (1U << consumer) | (1U << watcher);
    word bits = both, timeout[2] = { 0, 0 };
    word args[6] = { 1U + (unsigned)(consumer > watcher ? consumer : watcher),
        (word)&bits, 0, 0, (word)timeout, 0 };
    struct reply r;
    probe_call(1100, args, &r);
    return !r.error && r.value == (queued ? 2U : 0U) &&
        bits == (queued ? both : 0U);
}

/* Read two native UYVY frames directly into the producer's shared
 * mapping. Inspect them only through the consumer's independently mapped
 * address. The moving ramp distinguishes new frames from stale copies. */
static int
capture_pattern(volatile unsigned char *producer, volatile unsigned char *consumer)
{
    static const unsigned char bars[8][4] = {
        {128,235,128,235}, {16,210,146,210}, {166,170,16,170}, {54,145,34,145},
        {202,106,222,106}, {90,81,240,81}, {240,41,110,41}, {128,16,128,16}
    };
    enum { STRIDE = 1280, SIZE = STRIDE * 480 };
    word sums[2] = { 0, 0 };
    int video = trap3(OPEN, (long)"/dev/video0", 0, 0);

    if (video < 0)
        return 32;
    for (unsigned frame = 0; frame < 2; frame++) {
        if (trap3(1003, video, (long)producer, SIZE) != SIZE)
            return 33;
        for (unsigned i = 0; i < 320 * STRIDE; i++)
            if (consumer[i] != bars[(i % STRIDE) / 160][i % 4])
                return 34;
        for (unsigned i = 322 * STRIDE; i < 476 * STRIDE; i += 2) {
            if (consumer[i] != 128)
                return 35;
            sums[frame] = sums[frame] * 33 + consumer[i + 1];
        }
    }
    trap3(CLOSE, video, 0, 0);
    return sums[0] != sums[1] ? 0 : 36;
}

int
test_dm_pool(int lifetime, int capture)
{
    word pool[14] = { 4, FRAME, 4096, 1, 0, 0, 0, 0, 0, 0, 0, 1 };
    word attached[14] = { 0 }, block[16], other[16];
    int page_size = trap3(SYSMP, MP_PGSIZE, 0, 0);
    word pages;
    int producer = open_dms(), consumer = open_dms(), watcher = open_dms();
    word watch[2];
    volatile unsigned char *a, *b, *whole;

    for (unsigned i = 0; i < 16; i++)
        block[i] = other[i] = 0;
    if (producer < 0 || consumer < 0 || watcher < 0)
        return 20;
    if (page_size <= 0 || FRAME % page_size != 0)
        return 40;
    pages = FRAME / page_size;
    if (request(producer, CREATE, pool) || pool[4] != 4 * pages)
        return 21;
    attached[6] = pool[6];
    if (request(consumer, ATTACH, attached) || attached[0] != 4 ||
        attached[1] != FRAME || attached[4] != pool[4])
        return 22;
    watch[0] = pool[6];
    watch[1] = FRAME * 4;
    if (request(watcher, ADD_POLL, watch) || ready(watcher, 4) != 1)
        return 37;
    if (request(producer, ALLOC, block) || block[0] >> 16 != pool[6] ||
        block[1] != pages || block[5] != FRAME)
        return 23;
    other[0] = block[0];
    if (request(consumer, ATTACH_BLOCK, other) || other[2] != block[2])
        return 24;
    if (ready(watcher, 4) != 0 || ready(producer, 4) != 1)
        return 38;
    a = map_memory(producer, SELECT_BLOCK, block[0], FRAME);
    b = map_memory(consumer, SELECT_BLOCK, block[0], FRAME);
    whole = map_memory(consumer, SELECT_POOL, pool[6], 4 * FRAME);
    if (!a || !b || !whole)
        return 25;
    a[0] = 45;
    a[FRAME - 1] = 63;
    if (b[0] != 45 || b[FRAME - 1] != 63 || whole[block[2] * page_size] != 45 ||
        whole[block[2] * page_size + FRAME - 1] != 63)
        return 26;
    b[FRAME / 2] = 93;
    if (a[FRAME / 2] != 93)
        return 27;
    if (capture) {
        int result = capture_pattern(a, b);
        if (result)
            return result;
    }
    if (trap3(MUNMAP, (long)whole, 4 * FRAME, 0) ||
        trap3(MUNMAP, (long)a, FRAME, 0) ||
        trap3(MUNMAP, (long)b, FRAME, 0) ||
        trap3(IOCTL, consumer, RELEASE, block[0]) ||
        trap3(IOCTL, producer, RELEASE, block[0]))
        return 28;
    if (ready(watcher, 4) != 1 || request(watcher, DEL_POLL, watch) ||
        ready(watcher, 4) != 0)
        return 39;
    trap3(CLOSE, watcher, 0, 0);
    other[0] = (pool[6] << 16) | pool[0];  /* outside this pool */
    if (lifetime && request(consumer, ATTACH_BLOCK, other) == 0)
        return 29;
    trap3(CLOSE, producer, 0, 0);
    trap3(CLOSE, consumer, 0, 0);
    if (!lifetime)
        return 0;
    consumer = open_dms();
    if (consumer < 0 || request(consumer, ATTACH, attached) == 0)
        return 30;
    return trap3(CLOSE, consumer, 0, 0) != 0 ? 31 : 0;
}


/* Trace the real frame reference from dmFifoEnq to dmFifoDeq. IRIX stores
 * two zero-extended addresses in the dequeue argument on both 32-bit ABIs. */
int
test_dm_fifo(unsigned extra)
{
    enum {
        FIFO_CREATE = 0x64660201, FIFO_ATTACH = 0x64660202,
        ENQUEUE = 0x64660204, DEQUEUE = 0x64660205,
        GET_USER = 0x64660206, SET_USER = 0x64660207, NFILLED = 0x64660208
    };
    word params[14] = { 4, FRAME, 4096, 1 };
    word block[16], info[16];
    word fifo[10] = { 0, 4 }, peer[10] = { 0 }, watch[2];
    enum { HEADER = 128, MAX_EXTRA = 264, WORDS = (HEADER + MAX_EXTRA) / 4 };
    word entry[WORDS], received[WORDS + 1], user[40], echo[40];
    unsigned words = (HEADER + extra) / sizeof(word);
    unsigned long long output[2] = { (word)info, (word)received };
    volatile unsigned char *data;
    int pool = open_dms(), producer = open_dms(), consumer = open_dms();
    int watcher = open_dms();

    for (unsigned i = 0; i < 16; i++)
        block[i] = info[i] = 0;
    fifo[2] = extra;
    if (pool < 0 || producer < 0 || consumer < 0 || watcher < 0)
        return 50;
    if (request(pool, CREATE, params) || request(pool, ALLOC, block) ||
        request(producer, FIFO_CREATE, fifo))
        return 51;
    peer[0] = watch[0] = fifo[0];
    watch[1] = 0;
    if (request(consumer, FIFO_ATTACH, peer) || peer[1] != 4 ||
        peer[2] != extra || request(watcher, ADD_POLL, watch))
        return 52;
    for (unsigned i = 0; i < 40; i++) {
        user[i] = i + 37;
        echo[i] = 0;
    }
    if (request(producer, SET_USER, user) || request(consumer, GET_USER, echo))
        return 53;
    for (unsigned i = 0; i < 40; i++)
        if (echo[i] != user[i])
            return 54;
    data = map_memory(pool, SELECT_BLOCK, block[0], FRAME);
    if (!data)
        return 55;
    data[0] = 45;
    data[FRAME - 1] = 63;
    if (trap3(MUNMAP, (long)data, FRAME, 0))
        return 56;
    for (unsigned i = 0; i < words; i++) {
        entry[i] = 0;
        received[i] = 0;
    }
    received[words] = 0x55555555;
    entry[0] = HEADER;
    entry[4] = block[0];
    entry[words - 1] = 0x123456;
    if (!selected(consumer, watcher, 0) ||
        ready(watcher, 1) != 0 || request(consumer, NFILLED, 0) != 0 ||
        request(consumer, DEQUEUE, output) != -16 ||
        request(producer, ENQUEUE, entry) || ready(watcher, 1) != 1 ||
        ready(consumer, 1) != 1 || request(consumer, NFILLED, 0) != 0)
        return 57;
    if (!selected(consumer, watcher, 1))
        return 65;
    /* A queued record can contain zero, one or several samples. */
    entry[3] = 2;
    if (request(producer, ENQUEUE, entry) || request(consumer, NFILLED, 0) != 2 ||
        trap3(IOCTL, pool, RELEASE, block[0]))
        return 57;
    if (request(consumer, DEQUEUE, output))
        return 58;
    if (received[4] != block[0] || info[0] != block[0])
        return 61;
    if (received[words - 1] != 0x123456 || received[words] != 0x55555555)
        return 62;
    if (info[5] != FRAME)
        return 64;
    if (request(consumer, NFILLED, 0) != 2 ||
        trap3(IOCTL, consumer, RELEASE, received[4]) ||
        request(consumer, DEQUEUE, output) || received[3] != 2 ||
        request(producer, NFILLED, 0) != 0 || ready(watcher, 1) != 0 ||
        !selected(consumer, watcher, 0))
        return 63;
    data = map_memory(consumer, SELECT_BLOCK, received[4], FRAME);
    if (!data || data[0] != 45 || data[FRAME - 1] != 63)
        return 59;
    if (trap3(MUNMAP, (long)data, FRAME, 0) ||
        trap3(IOCTL, consumer, RELEASE, received[4]) ||
        request(watcher, DEL_POLL, watch))
        return 60;
    return 0;
}

/* Exercise the 32-bit device calls used by IRIX videod and Video Panel. */
typedef unsigned int u32;

enum { OPEN = 1005, CLOSE = 1006, IOCTL = 1054, READV = 1181, WRITEV = 1182 };
enum { CONNECT = 0x76690000, DISCONNECT = 0x76690001 };
enum { BOARD = 0x76640002, GET = 0x76690007, SET = 0x76690008, STATUS = 0x7669000b };

struct span { void *base; u32 length; };
struct query { u32 board; void *buffer; u32 length; };
struct board_info { char name[16]; u32 size, unit, flags, version; };
struct control { int id, value, node; };

extern int test_dm_peer(const char *, const char *, int);
extern int test_dm_fifo(unsigned);
extern int hold_dm_pool(void);
extern int check_dm_owner(const char *, int);
extern int test_dm_pool(int, int);
struct reply { u32 value, second, error; };
extern void probe_call(u32, const u32 *, struct reply *);
extern int trap3(int, long, long, long);

static int
device_ioctl(int fd, u32 command, void *arg)
{
    return trap3(IOCTL, fd, command, (long)arg);
}

static int
equal(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static int
vectors(void)
{
    unsigned char a[3] = { 1, 2, 3 }, b[3] = { 4, 5, 6 };
    struct span input[] = { { a, 2 }, { b, 2 } };
    char text[] = "vector I/O passed\n";
    struct span output[] = { { text, 7 }, { text + 7, sizeof(text) - 8 } };
    int fd = trap3(OPEN, (long)"/dev/zero", 0, 0);
    if (fd < 0)
        return 1;
    int count = trap3(READV, fd, (long)input, 2);
    trap3(CLOSE, fd, 0, 0);
    if (count != 4 || a[0] || a[1] || b[0] || b[1] || a[2] != 3 || b[2] != 6)
        return 2;
    return trap3(WRITEV, 1, (long)output, 2) == (int)sizeof(text) - 1 ? 0 : 3;
}

struct connection {
    int source, drain, channel, format, timing;
};

static int
connect_camera(int fd, int requested, int drain, int channel)
{
    struct connection setup = { 0, -42, requested, -1, -1 };
    int result = device_ioctl(fd, CONNECT, &setup);
    if (drain < 0)
        return result == -22 && setup.drain == -42;  /* IRIX EINVAL */
    return result == 0 && setup.drain == drain && setup.channel == channel &&
        setup.format == 0 && setup.timing == 0;
}

static int
disconnect_camera(int fd, int drain)
{
    int nodes[2] = { 0, drain };
    return device_ioctl(fd, DISCONNECT, nodes);
}

/* Both ABIs share this 20-byte setup and eight-byte teardown. The driver
 * chooses the first free drain independently of the requested channel. */
static int
connections(int fd)
{
    int other = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (other >= 0) {
        trap3(CLOSE, other, 0, 0);
        return 14;
    }
    if (!connect_camera(fd, 1, 0, 1) || !connect_camera(fd, 1, -1, 0) ||
        !connect_camera(fd, 2, 1, 0) || !connect_camera(fd, 2, -1, 0))
        return 15;
    if (disconnect_camera(fd, 0) || disconnect_camera(fd, 0) ||
        !connect_camera(fd, 2, 0, 1) || disconnect_camera(fd, 3) != -22)
        return 16;
    trap3(CLOSE, fd, 0, 0);  /* leave two outstanding routes */
    fd = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (fd < 0 || !connect_camera(fd, -1, -1, 0) ||
        !connect_camera(fd, 3, -1, 0) || !connect_camera(fd, 2, 0, 0) ||
        !connect_camera(fd, 2, 1, 1))
        return 17;
    return trap3(CLOSE, fd, 0, 0) != 0 ? 18 : 0;
}

/* libdmedia asks for nanoseconds since boot and an optional paired
 * 32-bit timeval. Check the footprint as well as an advancing clock. */
static int
media_time(void)
{
    struct { unsigned long long ust; u32 guard[2]; } first = { 0, { 11, 12 } };
    struct { u32 sec, usec, guard; } wall = { 0, 0, 13 };
    unsigned long long next;
    if (trap3(1040, 130, (long)&first.ust, (long)&wall) ||
        first.ust == 0 || !wall.sec || wall.usec >= 1000000 ||
        first.guard[0] != 11 || first.guard[1] != 12 || wall.guard != 13)
        return 87;
    if (trap3(1087, 0, 0, 25) < 0 ||
        trap3(1040, 130, (long)&next, 0) || next <= first.ust ||
        trap3(1040, 130, 0, 0) != -14)
        return 88;
    return 0;
}

/* The XiriBSD software counter is readable after close. Its mapping is
 * permanently read-only and cannot address other pages. */
static int
recorder_clock(void)
{
    struct reply r;
    u32 period = 0;
    int page = trap3(1056, 14, 0, 0);
    int offset = trap3(1040, 13, (long)&period, 0);
    int fd = trap3(OPEN, (long)"/dev/mmem", 0, 0);
    if (fd < 0 || page <= 0 || offset < 0 || offset > page - 4 ||
        (offset & 3) || period != 1000000 || trap3(1040, 165, 0, 0) != 32)
        return 101;
    u32 args[6] = { 0, page, 3, 2, fd, 0 };
    probe_call(1134, args, &r);
    if (!r.error)
        return 102;
    args[2] = 5;
    probe_call(1134, args, &r);
    if (!r.error)
        return 103;
    args[2] = 1;
    args[5] = page;
    probe_call(1134, args, &r);
    if (!r.error)
        return 104;
    args[5] = 0;
    probe_call(1134, args, &r);
    if (r.error || trap3(CLOSE, fd, 0, 0))
        return 105;
    volatile u32 *counter = (volatile u32 *)(r.value + offset);
    u32 first = *counter;
    if (trap3(1136, r.value, page, 3) == 0 || trap3(1087, 0, 0, 100) < 0)
        return 106;
    u32 elapsed = *counter - first;
    return elapsed && elapsed < 30000000 && !trap3(1135, r.value, page, 0) ? 0 : 107;
}

/* Probe a new private scratch path supplied by the caller on FFS. */
static int
recorder_scratch(const char *path)
{
    struct { u32 alignment, minimum, maximum, guard; } limits = { 0, 0, 0, 7 };
    enum { length = 4 * 1024 * 1024 };
    struct reply map;
    int zero = trap3(OPEN, (long)"/dev/zero", 2, 0);
    if (zero < 0)
        return 108;
    const u32 args[8] = { 0, length, 3, 2, (u32)zero, 0 };
    probe_call(1134, args, &map);
    trap3(CLOSE, zero, 0, 0);
    if (map.error)
        return 108;
    unsigned char *block = (unsigned char *)map.value;
    int fd = trap3(OPEN, (long)path, 0x8502, 0600); /* O_EXCL|O_CREAT|O_DIRECT|O_RDWR */
    if (fd < 0) {
        trap3(1135, (long)block, length, 0);
        return 108;
    }
    int result = 109;
    if (trap3(1062, fd, 30, (long)&limits) || limits.guard != 7 ||
        limits.alignment != 512 || limits.minimum != 512 || limits.maximum < length ||
        !(trap3(1062, fd, 3, 0) & 0x8000))
        goto out;
    /* Extend the new file first. FFS can then use direct I/O throughout
     * the overwrite and read, including the internal MAXPHYS boundaries. */
    if (trap3(1004, fd, (long)block, length) != length || trap3(1019, fd, 0, 0))
        goto out;
    for (unsigned i = 0; i < length; i += 512)
        block[i] = 1 + (i / 512) % 251;
    if (trap3(1004, fd, (long)block, length) != length || trap3(1019, fd, 0, 0))
        goto out;
    for (unsigned i = 0; i < length; i += 512)
        block[i] = 0;
    if (trap3(1003, fd, (long)block, length) != length)
        goto out;
    for (unsigned i = 0; i < length; i += 512)
        if (block[i] != 1 + (i / 512) % 251)
            goto out;
    if (trap3(1062, fd, 4, 0) || (trap3(1062, fd, 3, 0) & 0x8000) ||
        trap3(1062, fd, 4, 0x8000) || !(trap3(1062, fd, 3, 0) & 0x8000))
        goto out;
    result = 0;
out:
    trap3(1135, (long)block, length, 0);
    trap3(CLOSE, fd, 0, 0);
    trap3(1010, (long)path, 0, 0);
    return result;
}

/* libvl queries bytes waiting on its local stream after a board event. */
static int
socket_bytes(void)
{
    struct reply result;
    int pair[2], available = -1;
    const u32 args[8] = { 1, 2, 0, (u32)pair };
    char byte;
    probe_call(1155, args, &result);
    if (result.error || trap3(1004, pair[0], (long)"VL", 2) != 2 ||
        device_ioctl(pair[1], 0x4004667f, &available) || available != 2 ||
        trap3(1003, pair[1], (long)&byte, 1) != 1 || byte != 'V' ||
        device_ioctl(pair[1], 0x4004667f, &available) || available != 1)
        return 101;
    trap3(CLOSE, pair[0], 0, 0);
    return trap3(CLOSE, pair[1], 0, 0) ? 102 : 0;
}

static int
idle_events(int fd)
{
    const u32 masks[] = { 0x40, 0x140, 0x80000000U, 0xffffffffU };
    u32 e[3] = { 7, 8, 9 };
    if (device_ioctl(fd, 0x7669000a, e) || e[1] || e[2] != 9)
        return 89;
    u32 original = e[0];
    for (unsigned i = 0; i < sizeof(masks) / sizeof(*masks); i++) {
        e[0] = masks[i];
        e[1] = 17;
        if (device_ioctl(fd, 0x76690009, e) || e[0] != masks[i] || e[1] != 17)
            return 90;
        e[0] = 0;
        if (device_ioctl(fd, 0x7669000a, e) || e[0] != masks[i] || e[1] || e[2] != 9)
            return 91;
    }
    trap3(CLOSE, fd, 0, 0);
    fd = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (fd < 0 || device_ioctl(fd, 0x7669000a, e) || e[0] != 0xffffffffU || e[1])
        return 92;
    e[0] = original;
    if (device_ioctl(fd, 0x76690009, e))
        return 93;
    return trap3(CLOSE, fd, 0, 0) ? 94 : 0;
}

/* Xiri's adapter arms this route before starting the native camera.
 * The board fd should wake only after the video device captures a frame. */
static int
capture_event(int ctl)
{
    struct { int fd; short events, revents; } ready = { ctl, 1, 0 };
    u32 e[2] = { 0, 0 }, original, mask = 0x140;
    unsigned char pixels[4096];
    int drain = 0, video;
    if (device_ioctl(ctl, 0x7669000a, e))
        return 95;
    original = e[0];
    if (!connect_camera(ctl, 2, 0, 0) || device_ioctl(ctl, 0x76690009, &mask) ||
        device_ioctl(ctl, 0x78760001, &drain) || trap3(1087, (long)&ready, 1, 0))
        return 96;
    video = trap3(OPEN, (long)"/dev/video0", 0, 0);
    if (video < 0)
        return 97;
    for (unsigned bytes = 0; bytes < 640 * 480 * 2; bytes += sizeof(pixels))
        if (trap3(1003, video, (long)pixels, sizeof(pixels)) != sizeof(pixels))
            return 97;
    if (trap3(1087, (long)&ready, 1, 2000) != 1 || ready.revents != 1 ||
        device_ioctl(ctl, 0x7669000a, e) || e[0] != mask || e[1] != 0x40)
        return 98;
    drain = -1;
    if (device_ioctl(ctl, 0x78760001, &drain) || device_ioctl(ctl, 0x76690009, &original))
        return 99;
    trap3(CLOSE, video, 0, 0);
    return trap3(CLOSE, ctl, 0, 0) ? 100 : 0;
}

/* A stock Indy with HAL2 revision 4.1.0 reports this inventory record.
 * GETNDPRI reads the ordinary caller's priority without changing it. */
static int
indy_playback_devices(unsigned expected)
{
    struct { u32 next, class, type, controller, unit, state; } inventory[32];
    u32 args[6] = { 5, 2, (u32)(unsigned long)inventory, sizeof(inventory) };
    struct reply reply;
    probe_call(1040, args, &reply);
    if (reply.error || reply.value > sizeof(inventory) ||
        reply.value % sizeof(inventory[0]))
        return 101;
    unsigned matches = 0;
    for (unsigned i = 0; i < reply.value / sizeof(inventory[0]); ++i)
        if (inventory[i].class == 10 && inventory[i].type == 3 &&
            inventory[i].controller == 0 && inventory[i].unit == 0 &&
            inventory[i].state == 0x4010)
            matches++;
    if (matches != expected)
        return 102;
    return trap3(1056, 13, 21, 0) == 0 ? 0 : 103;
}

/* SGI ustestsema() adds the state of this n32 gate to its local count.
 * Verify that observing preposted wakes does not consume any of them. */
static int
usync_count(void)
{
    enum { USYNC = 1223, BLOCK = 2, WAKE = 4, COUNT = 11 };
    u32 gates[2] = { 0, 0 };
    struct {
        u32 version, pad, high, low;
        unsigned short policy, flags;
        u32 spare[5];
    } q = { .version = 1002, .low = (u32)&gates[0], .policy = 1 };
    long request = (long)&q;
    if (trap3(USYNC, COUNT, request, 0) != 0)
        return 61;
    for (int i = 1; i <= 2; i++) {
        if (trap3(USYNC, WAKE, request, 0) < 0)
            return 62;
        if (trap3(USYNC, COUNT, request, 0) != i)
            return 63;
    }
    q.low = (u32)&gates[1];
    if (trap3(USYNC, COUNT, request, 0) != 0)
        return 64;
    q.low = (u32)&gates[0];
    for (int i = 2; i > 0; i--) {
        if (trap3(USYNC, COUNT, request, 0) != i)
            return 65;
        if (trap3(USYNC, BLOCK, request, 0) < 0)
            return 66;
    }
    return trap3(USYNC, COUNT, request, 0) == 0 ? 0 : 67;
}

int
run(int argc, char **argv)
{
    if (N32 && argc == 2 && equal(argv[1], "usync-count"))
        return usync_count();
    int error = vectors();
    if (error)
        return error;
    if (argc == 2 && equal(argv[1], "indy-playback-devices"))
        return indy_playback_devices(1);
    if (argc == 2 && equal(argv[1], "indy-no-audio"))
        return indy_playback_devices(0);
    if (argc == 2 && equal(argv[1], "socket-bytes"))
        return socket_bytes();
    if (argc == 2 && equal(argv[1], "recorder-clock"))
        return recorder_clock();
    if (argc == 3 && equal(argv[1], "recorder-scratch"))
        return recorder_scratch(argv[2]);
    if (argc == 2 && equal(argv[1], "ust"))
        return media_time();
    if (argc == 3 && equal(argv[1], "peer-server"))
        return test_dm_peer(argv[2], 0, 0);
    if (argc == 4 && (equal(argv[1], "peer-own") || equal(argv[1], "peer-deny")))
        return test_dm_peer(argv[2], argv[3], equal(argv[1], "peer-deny"));
    if (argc == 2 && equal(argv[1], "fifo"))
        return test_dm_fifo(128);
    if (argc == 2 && equal(argv[1], "fifo-large"))
        return test_dm_fifo(264);
    if (argc == 2 && equal(argv[1], "pool-hold"))
        return hold_dm_pool();
    if (argc == 3 && (equal(argv[1], "pool-own") || equal(argv[1], "pool-deny")))
        return check_dm_owner(argv[2], equal(argv[1], "pool-deny"));
    if (argc == 2 && (equal(argv[1], "pool") || equal(argv[1], "pool-lifetime") ||
        equal(argv[1], "capture-pool")))
        return test_dm_pool(equal(argv[1], "pool-lifetime"), equal(argv[1], "capture-pool"));
    if (argc != 2 || !(equal(argv[1], "board") || equal(argv[1], "control") ||
        equal(argv[1], "readonly") || equal(argv[1], "events") ||
        equal(argv[1], "capture-event") || equal(argv[1], "connection") ||
        equal(argv[1], "source-switch")))
        return 4;
    int fd = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (fd < 0)
        return 5;

    if (equal(argv[1], "capture-event"))
        return capture_event(fd);
    if (equal(argv[1], "events"))
        return idle_events(fd);
    if (equal(argv[1], "connection"))
        return connections(fd);
    if (equal(argv[1], "source-switch")) {
        /* SGI Media Recorder selects the attached IndyCam before recording. */
        struct control input = { .id = 15, .value = 0, .node = 0 };
        return device_ioctl(fd, SET, &input) ? 14 : 0;
    }

    struct board_info info;
    unsigned char *p = (unsigned char *)&info;
    struct query q = { 0, &info, 8 };
    for (unsigned i = 0; i < sizeof(info); i++)
        p[i] = 0xce;
    if (device_ioctl(fd, BOARD, &q) != 8 || p[8] != 0xce)
        return 6;
    q.length = sizeof(info);
    if (device_ioctl(fd, BOARD, &q) != (int)sizeof(info) ||
        !equal(info.name, "vino") || info.size != sizeof(info) || info.version != 3)
        return 7;
    unsigned char status[6] = { 0xce, 0xce, 0xce, 0xce, 0xce, 0xce };
    if (device_ioctl(fd, STATUS, status) || status[4] != 1 || status[5] != 0xce)
        return 8;
    if (equal(argv[1], "board"))
        return 0;

    struct control c = { .id = 105 };  /* Digital source gain, 0..255 */
    if (device_ioctl(fd, GET, &c) || (unsigned)c.value > 255)
        return 9;
    int original = c.value;
    int changed = original == 32 ? 64 : 32;
    c.value = changed;
    error = device_ioctl(fd, SET, &c);
    if (equal(argv[1], "readonly")) {
        if (error == 0) {
            c.value = original;
            device_ioctl(fd, SET, &c);
        }
        return error == -13 ? 0 : 10;  /* IRIX EACCES */
    }
    if (error)
        return 11;
    c.value = -1;
    int matches = device_ioctl(fd, GET, &c) == 0 && c.value == changed;
    c.value = original;
    if (device_ioctl(fd, SET, &c))
        return 12;
    return matches ? 0 : 13;
}

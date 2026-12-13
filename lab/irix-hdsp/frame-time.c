/* Exercise the 24-byte AL frame-position result on an acquired stereo port. */
typedef unsigned int u32;
typedef unsigned long long u64;
struct reply { u32 value, second, error; };
extern void probe_call(u32, const u32 *, struct reply *);
extern int trap3(int, long, long, long);

struct observed {
    u64 frames;
    u32 head, tail;
    u64 ust;
    u32 guard;
};

static int
query(int fd, int selector, struct observed *pos)
{
    pos->guard = 0x57415645;
    return trap3(1054, fd, selector, (long)pos) || pos->guard != 0x57415645 ||
        (selector == 11 && (pos->head >= 8194 || pos->tail >= 8194 ||
         ((pos->head | pos->tail) & 1)));
}

static int
port_count(int master, int output)
{
    u32 q[] = {3, output ? 8 : 7, 0xffffffff};
    return trap3(1054, master, 5, (long)q) == 0 ? (int)q[2] : -1;
}

int
run(int argc, char **argv)
{
    const int output = argc == 2 && argv[1][0] == 'p';
    if (argc != 2 || (!output && argv[1][0] != 'r'))
        return 1;
    int master = trap3(1005, (long)"/dev/hdsp/hdsp0master", 2, 0);
    int before = port_count(master, output);
    if (before < 0)
        return 12;
    int fd = trap3(1005, (long)"/dev/hdsp/hdsp0r2", 2, 0);
    if (fd < 0 || trap3(1054, fd, 29, 0) || trap3(1054, fd, 10, 2))
        return 2;
    const u32 mmap_args[8] = { 0, 65536, 3, 1, (u32)fd, 0 };
    struct reply map;
    probe_call(1134, mmap_args, &map);
    if (map.error)
        return 3;
    volatile u32 *ring = (volatile u32 *)map.value;
    struct { u32 locations; unsigned char direction, pad[3]; } setup = {
        8198, (unsigned char)output, {0, 0, 0}
    };
    if (trap3(1054, fd, 3, (long)&setup))
        return 4;
    if (port_count(master, output) != before + 1)
        return 13;
    struct observed now, live, first;
    for (unsigned i = 0; i < 6; i++) {
        if (output)
            ring[1] = (ring[0] + 8192) % 8194;
        else
            ring[0] = ring[1];
        if (trap3(1087, 0, 0, 75) < 0 || query(fd, 19, &now) ||
            query(fd, 11, &live) ||
            live.ust != now.ust || !now.ust)
            return 5;
        if (i == 0) {
            first.frames = now.frames;
            first.ust = now.ust;
        }
    }
    /* The converter and ring frontier can differ by a hardware FIFO. */
    if (live.frames + 8194 < now.frames || now.frames + 8194 < live.frames)
        return 6;
    if (now.frames <= first.frames || now.ust <= first.ust)
        return 6;
    /* Reference profiles run at 44.1 or 48 kHz. Allow block boundaries. */
    u64 frames = now.frames - first.frames, ns = now.ust - first.ust;
    if (ns < 100000000 || ns > 3000000000ULL ||
        frames * 1000000000 < ns * 36000 || frames * 1000000000 > ns * 54000)
        return 7;
    /* AL stores the complement of the requested number of sample words.
     * With part of a block available, threshold zero arms a waiter, and
     * the largest threshold must return the direction's readiness bit. */
    struct { int fd; short events, revents; } pollfd = { fd, output ? 4 : 1, 0 };
    ring[3] = 0;
    if (trap3(1087, (long)&pollfd, 1, 0) != 0 || !ring[2])
        return 8;
    ring[3] = 8194;
    if (trap3(1087, (long)&pollfd, 1, 1000) != 1 ||
        !(pollfd.revents & pollfd.events))
        return 9;
    if (!output) {
        /* A full input ring stops the writer cursor. The converter keeps
         * running and its count includes audio lost to the overrun. */
        if (trap3(1087, 0, 0, 300) < 0 || query(fd, 11, &first) ||
            trap3(1087, 0, 0, 300) < 0 || query(fd, 11, &live) ||
            live.head != first.head || live.tail != first.tail ||
            (live.tail + 2) % 8194 != live.head ||
            live.frames < first.frames + 8194)
            return 10;
    }
    if (trap3(1135, (long)ring, 65536, 0) || trap3(1006, fd, 0, 0))
        return 11;
    /* The original driver can retire a closed stream asynchronously. */
    for (unsigned i = 0; i < 20; i++) {
        if (port_count(master, output) == before)
            return 0;
        if (trap3(1087, 0, 0, 100) < 0)
            break;
    }
    return 14;
}

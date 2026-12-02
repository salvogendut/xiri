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

int
run(int argc, char **argv)
{
    int error = vectors();
    if (error)
        return error;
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
        equal(argv[1], "readonly") || equal(argv[1], "connection")))
        return 4;
    int fd = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (fd < 0)
        return 5;

    if (equal(argv[1], "connection"))
        return connections(fd);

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

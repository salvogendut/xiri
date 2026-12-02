/* Exercise the 32-bit device calls used by IRIX videod and Video Panel. */
typedef unsigned int u32;

enum { OPEN = 1005, CLOSE = 1006, IOCTL = 1054, READV = 1181, WRITEV = 1182 };
enum { BOARD = 0x76640002, GET = 0x76690007, SET = 0x76690008, STATUS = 0x7669000b };

struct span { void *base; u32 length; };
struct query { u32 board; void *buffer; u32 length; };
struct board_info { char name[16]; u32 size, unit, flags, version; };
struct control { int id, value, node; };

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

int
run(int argc, char **argv)
{
    int error = vectors();
    if (error)
        return error;
    if (argc != 2 || !(equal(argv[1], "board") || equal(argv[1], "control") ||
        equal(argv[1], "readonly")))
        return 4;
    int fd = trap3(OPEN, (long)"/dev/vino", 0, 0);
    if (fd < 0)
        return 5;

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

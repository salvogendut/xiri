/* Compare the original packed AL2 clock query with AL's resource query. */
typedef unsigned int word;
extern int trap3(int, long, long, long);

struct param {
    word id, pad, value[2];
    short size, size2, used, used2;
};

static int
rate(int fd, word device, word code)
{
    struct param q[3] __attribute__((aligned(8)));
    volatile unsigned char *bytes = (volatile unsigned char *)q;
    for (unsigned i = 0; i < sizeof(q); i++)
        bytes[i] = 0;
    q[0].id = 3;
    q[1].id = 0x10000001;
    q[1].value[0] = device;
    q[2].id = 0x1000000d;
    if (trap3(1054, fd, 25, (long)q) < 0 || q[2].used != 1)
        return 0;
    return (code == 0 && q[2].value[0] == 48000) ||
        (code == 4 && q[2].value[0] == 44100);
}

int
run(void)
{
    const word guard = 0xa2a2a2a2;
    word values[] = {11, 3, guard, 0, guard, 20, guard,
        4, guard, 0x123456, guard, guard};
    int fd = trap3(1005, (long)"/dev/hdsp/hdsp0master", 2, 0);
    if (fd < 0 || trap3(1054, fd, 5, (long)values) != 0)
        return 1;
    if (values[0] != 11 || values[1] != 3 || values[3] != 0 ||
        values[5] != 20 || values[7] != 4 || values[9] != 0x123456 ||
        values[10] != guard || values[11] != guard)
        return 2;
    if (values[4] != 1 || values[6] == guard ||
        !rate(fd, 9, values[2]) || !rate(fd, 10, values[8]))
        return 3;
    return trap3(1006, fd, 0, 0) != 0;
}

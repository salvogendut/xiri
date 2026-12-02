/* Local integration probe for the Xiri video service descriptor. Run the
 * listener as the dedicated service account with fd 9 supplied by root. */
typedef unsigned int word;
extern int trap3(int, long, long, long);

enum { READ = 1003, WRITE = 1004, OPEN = 1005, CLOSE = 1006, IOCTL = 1054,
    ACCEPT = 1089, BIND = 1090, CONNECT = 1091, LISTEN = 1096, SOCKET = 1107 };
enum { POOL_ATTACH = 0x64660002, FOR_PEER = 0x78640001, CHECK_ID = 0x78640002 };

static int
transfer(int fd, int call, void *data, unsigned size)
{
    char *bytes = data;
    while (size) {
        int count = trap3(call, fd, (long)bytes, size);
        if (count <= 0)
            return -1;
        bytes += count;
        size -= count;
    }
    return 0;
}

static int
serve(int listener)
{
    for (unsigned i = 0; i < 4; i++) {
        word pool[14] = { 0 };
        int peer = trap3(ACCEPT, listener, 0, 0);
        int target = trap3(OPEN, (long)"/dev/dms", 2, 0);
        int results[3];
        if (peer < 0 || target < 0 || transfer(peer, READ, &pool[6], sizeof(word)))
            return 82;
        word request[4] = { peer, target, CHECK_ID, pool[6] };
        results[0] = trap3(IOCTL, 9, FOR_PEER, (long)request);
        request[2] = POOL_ATTACH;
        request[3] = (word)pool;
        results[1] = trap3(IOCTL, 9, FOR_PEER, (long)request);
        results[2] = trap3(IOCTL, target, FOR_PEER, (long)request);
        if (transfer(peer, WRITE, results, sizeof(results)))
            return 83;
        trap3(CLOSE, target, 0, 0);
        trap3(CLOSE, peer, 0, 0);
    }
    return 0;
}

int
test_dm_peer(const char *path, const char *id, int deny)
{
    struct { unsigned short family; char path[104]; } address = { 1, { 0 } };
    unsigned length = 0;
    int fd = trap3(SOCKET, 1, 2, 0);

    while (path[length] && length < sizeof(address.path) - 1) {
        address.path[length] = path[length];
        length++;
    }
    if (fd < 0 || !length || path[length])
        return 80;
    if (id == 0) {
        if (trap3(BIND, fd, (long)&address, length + 3) || trap3(LISTEN, fd, 4, 0))
            return 81;
        return serve(fd);
    }
    word pool = 0;
    for (; *id; id++) {
        if (*id < '0' || *id > '9' || pool > 3276)
            return 84;
        pool = 10 * pool + *id - '0';
    }
    int results[3];
    if (trap3(CONNECT, fd, (long)&address, length + 3) ||
        transfer(fd, WRITE, &pool, sizeof(pool)) ||
        transfer(fd, READ, results, sizeof(results)))
        return 85;
    return results[0] == (deny ? -13 : 0) && results[1] == (deny ? -22 : 0) &&
        results[2] == -13 ? 0 : 86;
}

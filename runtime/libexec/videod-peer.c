/* Private extension for the qualified Indy and Octane video servers. The native
 * supervisor supplies fd 9. Request identity comes from the kernel's
 * LOCAL_PEEREID for the client socket, including buffered VL requests. */
#include "videod-capture.h"
typedef unsigned int word;
struct client {
    word index, resource_base;
    const unsigned char *request;
    int socket;
};
typedef int (*handler)(struct client *);
extern handler ProcVector[256];
extern int ProcRegister(struct client *);
extern int _accept(int, void *, int *);
extern int _ioctl(int, unsigned long, void *);
extern int fcntl(int, int, ...);
extern int _close(int);

int
close(int fd)
{
    capture_closed(fd);
    evo_closed(fd);
    return _close(fd);
}

enum { SERVICE = 9, FOR_PEER = 0x78640001, CHECK_ID = 0x78640002 };
static handler saved[256];
static int peer = -1;

static int
peer_op(int client, int fd, word op, word arg)
{
    word call[4] = { (word)client, (word)fd, op, arg };
    return _ioctl(SERVICE, FOR_PEER, call);
}

static int
dispatch(struct client *client)
{
    const unsigned char *req = client->request;
    handler apply = saved[req[0]];
    int previous = peer, result;

    peer = client->socket;
    /* libdmedia may reuse a handle attached by a previous request.
     * Check both supplied handles before the vendor server consults its
     * cache. An empty handle asks the server to allocate an object. */
    if (apply == ProcRegister) {
        const word *args = (const word *)req;
        if ((((unsigned)req[2] << 8) | req[3]) < 7 ||
            (args[2] & 0xffc00000U) != client->resource_base ||
            (args[3] & 0xffc00000U) != client->resource_base ||
            (args[4] && peer_op(peer, -1, CHECK_ID, args[4]) < 0) ||
            (args[5] && peer_op(peer, -1, CHECK_ID, args[5]) < 0)) {
            peer = previous;
            return 10;  /* VLBadAccess */
        }
    }
    result = apply(client);
    peer = previous;
    return result;
}

int
accept(int fd, void *address, int *length)
{
    int client = _accept(fd, address, length);

    if (client < 0)
        return client;
    if (fcntl(SERVICE, 2, 1) < 0) { /* F_SETFD, FD_CLOEXEC */
        close(client);
        return -1;
    }
    /* The server can reinitialize the table after its last client exits. */
    for (unsigned i = 0; i < 256; i++) {
        if (ProcVector[i] != 0 && ProcVector[i] != dispatch) {
            saved[i] = ProcVector[i];
            ProcVector[i] = dispatch;
        }
    }
    return client;
}

int
ioctl(int fd, unsigned long op, void *arg)
{
    if (op == 0x7664000a || (op >> 16) == 0x6d67)
        return evo_request(fd, peer, op, arg, peer_op);
    switch (op) {
    case 0x76690002:
        return capture_start(fd, peer, arg, peer_op);
    case 0x76690009:
        return capture_mask(fd, arg);
    case 0x7669000a:
        return capture_events(fd, arg);
    case 0x76690003:
        return capture_wait(fd, arg);
    case 0x76690004:
        return capture_stop(fd, peer, (word)arg);

    case 0x64660001: case 0x64660002: /* create/attach pool */
    case 0x64660201: case 0x64660202: /* create/attach FIFO */
    case 0x64660302: case 0x64660303: /* register/remove poll */
        if (peer >= 0)
            return peer_op(peer, fd, op, (word)arg);
        break;
    }
    return _ioctl(fd, op, arg);
}

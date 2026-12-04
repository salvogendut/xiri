/* SGI videod opens a TCP listener before its local Video Library socket.
 * Run it with -pn so it can serve the desktop over AF_UNIX alone.
 * _socket is the public socket() entry's underlying IRIX libc symbol. */
extern int _socket(int, int, int);
extern int setoserror(int);

int
socket(int domain, int type, int protocol)
{
    if (domain == 1) /* IRIX AF_UNIX */
        return _socket(domain, type, protocol);

    setoserror(124); /* IRIX EAFNOSUPPORT */
    return -1;
}

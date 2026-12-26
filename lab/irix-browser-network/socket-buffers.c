/* Measure fresh AF_UNIX and AF_INET stream sockets without a peer.
 * Keep the raw IRIX option numbers and return values in each record. */
#include "socket-probe.h"

int
main(void)
{
	static const int sizes[] = { 0, 8192, 65536, 131072 };
	int out[2 * 2 * 4 * 8], n = 0;

	for (int domain = 1; domain <= 2; ++domain) {
		int fd = call(1107, domain, 2, 0, 0, 0);
		if (fd < 0)
			return 1;
		for (int name = 0x1001; name <= 0x1002; ++name) {
			for (int i = 0; i < 4; ++i) {
				int size = sizes[i], value = -1;
				int length = sizeof(value);

				out[n++] = domain;
				out[n++] = name;
				out[n++] = size;
				out[n++] = i ? call(1105, fd, 0xffff, name,
				    PTR(&size), sizeof(size)) : 0;
				out[n++] = call(1095, fd, 0xffff, name,
				    PTR(&value), PTR(&length));
				out[n++] = value;
				out[n++] = length;
				out[n++] = 0;
			}
		}
		call(1006, fd, 0, 0, 0, 0);
	}
	return call(1004, 1, PTR(out), sizeof(out), 0, 0) == sizeof(out) ? 0 : 2;
}

/* Exercise genfb's Xorg mapping from single user mode on a private IP30. */
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <dev/wscons/wsconsio.h>

#include <err.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WIDTH 1280
#define HEIGHT 1024
static uint32_t image[HEIGHT][WIDTH];

static uint32_t
pixel(unsigned pattern, unsigned x, unsigned y)
{
	if (pattern == 0)
		return 0x21354b;
	if (pattern == 1)
		return 0xf4a139;
	if (pattern == 4)
		return x == 0 || x == WIDTH/3 || x == 2*WIDTH/3 || x == WIDTH-1 ?
		    0xf4a139 : 0x21354b;
	uint32_t rgb = ((17 + x + 3*y) & 255) << 16 |
	    ((43 + 5*x + y) & 255) << 8 | ((155 ^ x ^ y) & 255);
	return pattern == 2 ? rgb : rgb ^ 0xffffff;
}

int
main(void)
{
	struct wsdisplay_fbinfo info;
	int fd, mode;
	unsigned stride;
	uint32_t *fb;
	char line[128];

	fd = open("/dev/ttyE0", O_RDWR);
	if (fd < 0 || ioctl(fd, WSDISPLAYIO_GINFO, &info) ||
	    ioctl(fd, WSDISPLAYIO_LINEBYTES, &stride))
		err(1, "framebuffer");
	if (info.width != WIDTH || info.height != HEIGHT || info.depth != 32 ||
	    stride != sizeof(image[0]))
		errx(1, "unexpected wsdisplay geometry");
	mode = WSDISPLAYIO_MODE_DUMBFB;
	if (ioctl(fd, WSDISPLAYIO_SMODE, &mode))
		err(1, "DUMBFB");
	fb = mmap(NULL, sizeof(image), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (fb == MAP_FAILED)
		err(1, "mmap");

	setbuf(stdout, NULL);
	puts("HQ4_READY");
	while (fgets(line, sizeof(line), stdin)) {
		unsigned pattern, x, y, w, h;
		if (strcmp(line, "done\n") == 0)
			break;
		if (strcmp(line, "stats\n") == 0) {
			if (system("vmstat -ev | grep '^hq4fb0 '") != 0)
				errx(1, "missing hq4fb counters");
			puts("HQ4_STATS");
			continue;
		}
		if (sscanf(line, "%u %u %u %u %u", &pattern, &x, &y, &w, &h) != 5 ||
		    pattern > 4 || x >= WIDTH || y >= HEIGHT || w == 0 || h == 0 ||
		    w > WIDTH - x || h > HEIGHT - y)
			errx(1, "invalid test rectangle");
		for (unsigned r = 0; r < h; r++)
			for (unsigned i = 0; i < w; i++)
				image[r][i] = pixel(pattern, i, r);
		/* Keep pattern generation outside the timed interval. */
		puts("HQ4_ARMED");
		if (!fgets(line, sizeof(line), stdin) || strcmp(line, "go\n") != 0)
			errx(1, "missing trigger");
		for (unsigned r = 0; r < h; r++)
			memcpy(fb + (y + r) * WIDTH + x, image[r], w * sizeof(*fb));
		puts("HQ4_DRAWN");
	}

	mode = WSDISPLAYIO_MODE_EMUL;
	if (munmap(fb, sizeof(image)) || ioctl(fd, WSDISPLAYIO_SMODE, &mode) ||
	    close(fd))
		err(1, "restore wsdisplay");
	return 0;
}

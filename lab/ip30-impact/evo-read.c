/*
 * Native video(4) test. Capture one stream per open and write the three
 * consecutive UYVY streams to stdout. Only the lab harness uses this.
 */
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/videoio.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The private guest test image uses the matching evoio.h API. */
#include <evoio.h>

static void
capture(unsigned int mode, unsigned int width, unsigned int height, int count)
{
	static unsigned char image[720 * 486 * 2];
	struct v4l2_capability cap;
	struct v4l2_frmsizeenum size = {
		.index = mode,
		.pixel_format = V4L2_PIX_FMT_UYVY
	};
	struct v4l2_format fmt = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE };
	struct v4l2_pix_format *pix = &fmt.fmt.pix;
	unsigned int bytes = width * height * 2;
	struct pollfd event = { .fd = open("/dev/evoctl0", O_RDONLY),
	    .events = POLLIN };
	uint32_t flag = 1;
	int fd;

	if (event.fd < 0)
		err(1, "control open");
	if (ioctl(event.fd, EVOIOC_WATCH, &flag) < 0)
		err(1, "enable notifications");
	if (poll(&event, 1, 100) != 0)
		errx(1, "spurious event before capture");

	if ((fd = open("/dev/video0", O_RDWR)) < 0)
		err(1, "open");
	if (open("/dev/video0", O_RDONLY | O_NONBLOCK) != -1 || errno != EBUSY)
		errx(1, "expected EBUSY for a second reader");
	if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == -1)
		err(1, "VIDIOC_QUERYCAP");
	if (strcmp((char *)cap.driver, "evo") != 0 ||
	    !(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE))
		errx(1, "expected EVO video capture");
	if (ioctl(fd, VIDIOC_ENUM_FRAMESIZES, &size) == -1)
		err(1, "VIDIOC_ENUM_FRAMESIZES");
	if (size.type != V4L2_FRMSIZE_TYPE_DISCRETE ||
	    size.discrete.width != width || size.discrete.height != height)
		errx(1, "unexpected size for mode %u", mode);

	/* An overlay request carries pointers with a different layout. */
	fmt.type = V4L2_BUF_TYPE_VIDEO_OVERLAY;
	if (ioctl(fd, VIDIOC_TRY_FMT, &fmt) != -1 || errno != EINVAL)
		errx(1, "expected EINVAL for overlay request");
	fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	pix->width = width;
	pix->height = height;
	pix->pixelformat = V4L2_PIX_FMT_UYVY;
	if (ioctl(fd, VIDIOC_TRY_FMT, &fmt) == -1)
		err(1, "VIDIOC_TRY_FMT");
	if (pix->width != width || pix->height != height ||
	    pix->field != V4L2_FIELD_INTERLACED)
		errx(1, "unexpected TRY_FMT result");
	if (ioctl(fd, VIDIOC_S_FMT, &fmt) == -1)
		err(1, "VIDIOC_S_FMT");
	memset(&fmt.fmt, 0, sizeof(fmt.fmt));
	if (ioctl(fd, VIDIOC_G_FMT, &fmt) == -1)
		err(1, "VIDIOC_G_FMT");
	if (fmt.type != V4L2_BUF_TYPE_VIDEO_CAPTURE ||
	    pix->width != width || pix->height != height ||
	    pix->field != V4L2_FIELD_INTERLACED ||
	    pix->pixelformat != V4L2_PIX_FMT_UYVY ||
	    pix->bytesperline != width * 2 || pix->sizeimage != bytes)
		errx(1, "unexpected format %ux%u stride %u size %u",
		    pix->width, pix->height, pix->bytesperline, pix->sizeimage);

	for (int n = 0; n < count; n++) {
		ssize_t got = read(fd, image, bytes);
		if (got < 0)
			err(1, "capture");
		if ((size_t)got != bytes)
			errx(1, "short frame %d (%zd bytes)", n, got);
		if (n == 0 && (ioctl(fd, VIDIOC_S_FMT, &fmt) != -1 ||
		    errno != EBUSY))
			errx(1, "expected EBUSY changing an active stream");
		if (n == 0 && (poll(&event, 1, 2000) != 1 ||
		    !(event.revents & POLLIN) ||
		    ioctl(event.fd, EVOIOC_READY, &flag) < 0 || !flag))
			errx(1, "missing capture event");
		if (fwrite(image, 1, bytes, stdout) != bytes)
			err(1, "write");
	}
	flag = 0;
	if (ioctl(event.fd, EVOIOC_WATCH, &flag) < 0 ||
	    poll(&event, 1, 100) != 0)
		errx(1, "could not disable notifications");
	if (close(event.fd) < 0 || close(fd) < 0)
		err(1, "close");
	fprintf(stderr, "%u x %u, %d complete frames\n", width, height, count);
}

int
main(int argc, char **argv)
{
	int count;

	if (argc != 2 || (count = atoi(argv[1])) < 2 || count > 16)
		errx(1, "usage: evo-read 2..16");
	alarm(60);
	capture(0, 720, 486, count);
	capture(1, 640, 480, count);
	capture(2, 640, 486, count);
	if (fflush(stdout) != 0)
		err(1, "fflush");
	return 0;
}

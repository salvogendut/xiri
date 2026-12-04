/* Compare the native audio(4) readable-byte count with a nonblocking read
 * after several hardware blocks have accumulated at another sample rate. */
#include <sys/audioio.h>
#include <sys/ioctl.h>
#include <err.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int
main(void)
{
	audio_info_t hardware, track;
	int fd, bytes;

	fd = open("/dev/audio0", O_RDONLY | O_NONBLOCK);
	if (fd == -1 || ioctl(fd, AUDIO_GETFORMAT, &hardware) == -1)
		err(1, "open capture track");
	unsigned rate = hardware.record.sample_rate == 48000 ? 44100 : 48000;
	AUDIO_INITINFO(&track);
	track.record.sample_rate = rate;
	track.record.channels = 2;
	track.record.precision = 16;
	track.record.encoding = AUDIO_ENCODING_SLINEAR_BE;
	if (ioctl(fd, AUDIO_SETINFO, &track) == -1 ||
	    ioctl(fd, AUDIO_GETBUFINFO, &track) == -1)
		err(1, "set capture rate");
	if (track.record.sample_rate != rate || track.blocksize == 0)
		errx(1, "capture format mismatch");

	for (unsigned i = 0; i < 100; i++) {
		if (ioctl(fd, FIONREAD, &bytes) == -1)
			err(1, "readable bytes");
		if (bytes >= 3 * (int)track.blocksize)
			break;
		usleep(10000);
	}
	if (bytes < 3 * (int)track.blocksize)
		errx(1, "fewer than three blocks queued");
	void *data = malloc(bytes);
	if (!data)
		err(1, "malloc");
	ssize_t received = read(fd, data, bytes);
	printf("hardware=%u track=%u block=%u available=%d received=%zd\n",
	    hardware.record.sample_rate, rate, track.blocksize, bytes, received);
	free(data);
	close(fd);
	/* FIONREAD reports whole nominal blocks. Each conversion can round
	 * the last stereo frame down at a fractional rate ratio. */
	int blocks = bytes / (int)track.blocksize;
	return received >= bytes - 4 * blocks && received <= bytes ? 0 : 1;
}

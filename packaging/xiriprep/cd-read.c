/* Read selected IRIX inst archive records from one mounted EFS CD.
 * The local plan supplies all paths, offsets and digests. Nothing from the
 * CD is run or used as an output pathname. The caller owns a private tree. */
#include <sys/endian.h>
#include <sys/stat.h>
#include <archive.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sha2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_RECORD (16 * 1024 * 1024)

static unsigned
number(const char *text, unsigned limit)
{
	char *end;
	unsigned long n;

	errno = 0;
	n = strtoul(text, &end, 10);
	if (errno || *end || end == text || n > limit)
		errx(1, "invalid CD record integer: %s", text);
	return (unsigned)n;
}

static void
directory(const char *path)
{
	struct stat st;
	if (mkdir(path, 0755) == -1 &&
	    (errno != EEXIST || lstat(path, &st) || !S_ISDIR(st.st_mode)))
		errx(1, "cannot create staging directory %s", path);
}

static char *
destination(char *path)
{
	const char *vendor = "/emul/irix/";
	const char *fonts = "/usr/local/share/xiri/fonts/";
	if ((strncmp(path, vendor, strlen(vendor)) && strncmp(path, fonts, strlen(fonts))) ||
	    strstr(path, "//") || strstr(path, "/./") || strstr(path, "/../") ||
	    !strcmp(strrchr(path, '/'), "/.") || !strcmp(strrchr(path, '/'), "/..") ||
	    path[strlen(path) - 1] == '/')
		errx(1, "invalid destination: %s", path);
	/* The only accepted existing parents are actual directories. */
	for (char *p = path + 1; (p = strchr(p, '/')) != NULL; p++) {
		*p = 0;
		directory(path + 1);
		*p = '/';
	}
	return path + 1;
}

static void
unpack(void *stored, size_t count, void *plain, size_t size)
{
	struct archive *a = archive_read_new();
	struct archive_entry *entry;
	unsigned char extra;

	/* Remove exactly the inst compress(1) layer. Fonts named *.pcf.Z
	 * must retain their own compression. Never auto-detect a tar tree. */
	if (!a || archive_read_support_format_raw(a) != ARCHIVE_OK ||
	    archive_read_support_filter_compress(a) != ARCHIVE_OK ||
	    archive_read_open_memory(a, stored, count) != ARCHIVE_OK ||
	    archive_filter_count(a) != 2 || archive_filter_code(a, 0) != ARCHIVE_FILTER_COMPRESS ||
	    archive_read_next_header(a, &entry) != ARCHIVE_OK ||
	    archive_read_data(a, plain, size) != (ssize_t)size ||
	    archive_read_data(a, &extra, 1) != 0)
		errx(1, "invalid compress record or unexpected length");
	if (archive_read_free(a) != ARCHIVE_OK)
		errx(1, "cannot finish decompressing inst record");
}

static void
copy_file(int dist, char **fields)
{
	const char *image = fields[2], *name = fields[6], *hash = fields[7];
	unsigned start = number(fields[3], INT_MAX);
	unsigned size = number(fields[4], MAX_RECORD);
	unsigned compressed = number(fields[5], MAX_RECORD);
	char *dest = destination(fields[9]);
	char hdr[2], record[PATH_MAX], hex[SHA256_DIGEST_STRING_LENGTH];
	struct stat st;
	unsigned char *plain, *stored;
	int fd;

	if (strchr(image, '/') || !*image || !*name || strlen(name) >= sizeof(record) ||
	    (strcmp(fields[8], "0444") && strcmp(fields[8], "0555")))
		errx(1, "invalid CD record for %s", dest);
	fd = openat(dist, image, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd == -1 || fstat(fd, &st) || !S_ISREG(st.st_mode))
		errx(1, "cannot open regular CD archive %s", image);
	FILE *in = fdopen(fd, "rb");
	if (!in || fseeko(in, start, SEEK_SET) || fread(hdr, 1, 2, in) != 2 ||
	    be16dec(hdr) != strlen(name) || fread(record, 1, strlen(name), in) != strlen(name) ||
	    memcmp(record, name, strlen(name)))
		errx(1, "unexpected record in %s at %u for %s", image, start, name);
	plain = malloc(size ? size : 1);
	stored = compressed ? malloc(compressed) : plain;
	size_t n = compressed ? compressed : size;
	if (!plain || !stored || fread(stored, 1, n, in) != n || fclose(in))
		errx(1, "cannot read %s from %s", name, image);
	if (compressed) {
		unpack(stored, compressed, plain, size);
		free(stored);
	}
	if (!SHA256_Data(plain, size, hex) || strcmp(hex, hash))
		errx(1, "CD digest mismatch for %s in %s", name, image);
	FILE *out = fopen(dest, "wx");
	if (!out || fwrite(plain, 1, size, out) != size ||
	    fchmod(fileno(out), !strcmp(fields[8], "0555") ? 0555 : 0444) || fclose(out))
		err(1, "write %s", dest);
	free(plain);
}

/*
 * inst -Y seeks to the selected records by offset in each software image.
 * Stage the product and IDB in full, but keep the .sw files sparse. These
 * files live outside the published emulation tree and are only used by inst.
 */
static void
copy_part(int dist, char **fields)
{
	const char *disc = fields[1], *name = fields[2], *subdir;
	unsigned start = number(fields[3], INT_MAX);
	unsigned count = number(fields[4], MAX_RECORD);
	unsigned size = number(fields[5], INT_MAX);
	char hex[SHA256_DIGEST_STRING_LENGTH], path[PATH_MAX];
	struct stat st;

	if (!strcmp(disc, "foundation1"))
		subdir = "inst/foundation";
	else if (!strcmp(disc, "overlay1") || !strcmp(disc, "overlay2"))
		subdir = "inst/overlay";
	else
		errx(1, "unexpected installer disc %s", disc);
	if (!*name || *name == '.' || strchr(name, '/') || !count ||
	    start > size || count > size - start ||
	    snprintf(path, sizeof(path), "%s/%s", subdir, name) >= (int)sizeof(path))
		errx(1, "invalid installer range in %s", name);
	int fd = openat(dist, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd == -1 || fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size != size)
		errx(1, "unexpected installer source %s", name);
	FILE *in = fdopen(fd, "rb");
	void *data = malloc(count);
	if (!in || !data || fseeko(in, start, SEEK_SET) ||
	    fread(data, 1, count, in) != count || fclose(in))
		errx(1, "cannot read installer range in %s", name);
	if (!SHA256_Data(data, count, hex) || strcmp(hex, fields[6]))
		errx(1, "CD digest mismatch for %s at %u", name, start);
	directory("inst");
	directory(subdir);
	fd = open(path, O_WRONLY | O_NOFOLLOW | O_NONBLOCK |
	    (start == 0 ? O_CREAT | O_EXCL : 0), 0600);
	if (fd == -1 || fstat(fd, &st) || !S_ISREG(st.st_mode) ||
	    (start == 0 ? ftruncate(fd, size) != 0 : st.st_size != size) ||
	    pwrite(fd, data, count, start) != (ssize_t)count || close(fd))
		errx(1, "cannot stage installer range in %s", name);
	free(data);
}

int
main(int argc, char **argv)
{
	char *line = NULL;
	size_t cap = 0, count = 0;
	ssize_t len;
	int dist = -1;

	if (argc != 5)
		errx(2, "usage: cd-read plan disc-id dist-directory private-tree");
	FILE *plan = fopen(argv[1], "r");
	if (!plan)
		err(1, "open CD plan");
	if (strcmp(argv[2], "tree")) {
		dist = open(argv[3], O_DIRECTORY | O_RDONLY | O_NOFOLLOW);
		if (dist == -1)
			err(1, "open CD dist directory");
	}
	if (chdir(argv[4]) == -1)
		err(1, "enter staging tree");
	umask(022);
	while ((len = getline(&line, &cap, plan)) >= 0) {
		char *p = line, *fields[10];
		size_t n = 0;
		if (!len || line[len - 1] != '\n' || memchr(line, '\0', len))
			errx(1, "invalid CD plan line");
		line[len - 1] = '\0';
		while (p && n < 10)
			fields[n++] = strsep(&p, "|");
		if (p || n < 2)
			errx(1, "invalid CD plan row");
		if (strcmp(fields[1], argv[2]) || !strcmp(fields[0], "disc"))
			continue;
		if (dist != -1 && n == 10 &&
		    (!strcmp(fields[0], "f") || !strcmp(fields[0], "tool")))
			copy_file(dist, fields);
		else if (dist != -1 && n == 7 && !strcmp(fields[0], "part"))
			copy_part(dist, fields);
		else if (dist == -1 && n == 4 && !strcmp(fields[0], "d"))
			directory(destination(fields[2]));
		else if (dist == -1 && n == 4 && !strcmp(fields[0], "s")) {
			if (symlink(fields[3], destination(fields[2])) == -1)
				err(1, "create link %s", fields[2]);
		} else
			errx(1, "invalid record in CD plan");
		count++;
	}
	if (ferror(plan) || !count)
		errx(1, "empty or unreadable CD plan for %s", argv[2]);
	printf("Verified %zu entries for %s\n", count, argv[2]);
	return 0;
}

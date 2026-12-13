/* Run as a 32-bit NetBSD process on a mounted EFS filesystem. */
#include <sys/mount.h>
#include <fs/efs/efs_mount.h>

#include <err.h>
#include <stdio.h>
#include <stdlib.h>

int
main(int argc, char **argv)
{
	struct efs_args args;
	const size_t lengths[] = { sizeof(args), 0 };

	if (argc != 2 || sizeof(args) != 8)
		errx(EXIT_FAILURE, "usage: 32-bit efs-getargs <EFS mount point>");

	for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
		args.fspec = argv[1];
		args.version = -1;
		int n = mount(MOUNT_EFS, argv[1], MNT_GETARGS, &args, lengths[i]);
		if (n < 0)
			err(EXIT_FAILURE, "MNT_GETARGS");
		if (n != (int)sizeof(args) || args.fspec != NULL ||
		    args.version != EFS_MNT_VERSION)
			errx(EXIT_FAILURE, "unexpected EFS arguments, length %d", n);
		printf("length=%zu returned=%d fspec=NULL version=%d\n",
		    lengths[i], n, args.version);
	}
	return EXIT_SUCCESS;
}

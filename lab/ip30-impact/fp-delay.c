/* Check MIPS FP emulation during fixed-function lighting. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int
main(void)
{
	volatile float x = 0x1.0ead66p-3f;
	volatile float y = 0x1.99999ap+5f;
	float z;
	int fallthrough;

	/* The result is subnormal. On R10000 the multiply may require
	 * software emulation. Resuming at EPC+4 instead of the branch
	 * target would execute the instruction after the delay slot.
	 */
	__asm__ volatile(
	    ".set push\n\t"
	    ".set noreorder\n\t"
	    "move %0, $0\n\t"
	    "b 1f\n\t"
	    "mul.s %1, %2, %3\n\t"
	    "addiu %0, $0, 1\n\t"
	    "1:\n\t"
	    ".set pop"
	    : "=&r"(fallthrough), "=f"(z)
	    : "f"(0x1p-126f), "f"(0.5f));
	if (fallthrough || z != 0x1p-127f) {
		fprintf(stderr, "mul.s delay slot fell through %d, result %a\n",
		    fallthrough, z);
		return EXIT_FAILURE;
	}
	z = powf(x, y);
	if (z != 0x1p-149f) {
		fprintf(stderr, "unexpected subnormal powf result %a\n", z);
		return EXIT_FAILURE;
	}
	/* In a specular MAD, even the smallest highlight must preserve
	 * the diffuse mantissa in either order of the final addition. */
	volatile float diffuse = 0x1.820acap-3f;
	if (diffuse + z != diffuse || z + diffuse != diffuse) {
		fprintf(stderr, "subnormal add changed diffuse %a to %a or %a\n",
		    diffuse, diffuse + z, z + diffuse);
		return EXIT_FAILURE;
	}
	puts("IP30_FP_DELAY_PASS");
	return EXIT_SUCCESS;
}

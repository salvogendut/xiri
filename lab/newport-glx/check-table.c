/* Compile with a native C99 compiler. Test the VC2 table independently of IRIS. */
#include "display-table.h"
#include <assert.h>

int
main(void)
{
    uint16_t ram[64];
    const unsigned base = 0x1800;
    const struct did_box clip[] = {{0,1,3,3}, {5,1,7,3}, {2,3,6,4}};
    size_t used = build_display_table(ram, 64, base, 7, 5, clip, 3);
    assert(used && ram[5] == 0xffff && ram[1] == ram[2] && ram[0] == ram[4]);
    for (int y = 0; y < 5; y++) {
        unsigned idx = ram[y] - base;
        assert(idx < used && ram[idx] >> 5 == 0);
        for (int x = 0; x < 7; x++) {
            assert(idx + 1 < used);
            if ((unsigned)x == ram[idx+1] >> 5)
                idx++;
            unsigned visible = ((y == 1 || y == 2) && (x < 3 || x >= 5)) ||
                (y == 3 && x >= 2 && x < 6);
            assert((ram[idx] & 31) == visible);
        }
        assert(ram[idx+1] == 0xffe0);
    }
    assert(build_display_table(ram, used, base, 7, 5, clip, 3) == used);
    assert(!build_display_table(ram, used-1, base, 7, 5, clip, 3));
    assert(!build_display_table(ram, 64, 32767, 7, 5, clip, 3));
    const struct did_box overlapping[] = {{1,1,5,4}, {4,1,6,4}};
    assert(!build_display_table(ram, 64, base, 7, 5, overlapping, 2));
    return 0;
}

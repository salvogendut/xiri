/* Host-side test of the GLX fast path. The guest tests compare real GL
 * rendering with stock Xorg. Here we can exhaust the 16-bit lengths. */
#include <assert.h>
#include <stdint.h>

typedef int Bool;
typedef uint16_t CARD16;
typedef float GLfloat;
typedef signed char GLbyte;

enum { FALSE, TRUE };
enum { X_GLrop_Normal3fv = 30, X_GLrop_TexCoord2fv = 54, X_GLrop_Vertex3fv = 70 };
#define __GLX_RENDER_HDR_SIZE 4
#define GET_DISPATCH() (&called)
#define CALL_Normal3fv(d, args) record(d, 30, args)
#define CALL_TexCoord2fv(d, args) record(d, 54, args)
#define CALL_Vertex3fv(d, args) record(d, 70, args)

static GLfloat packet[] = {0, 1, -2, 3};
static int called;

static void
record(int *dispatch, int opcode, const GLfloat *v)
{
    assert(!*dispatch && v == packet + 1);
    *dispatch = opcode;
}

#include "impact-dispatch.h"

static void
check(Bool swapped, CARD16 opcode, CARD16 length, int expected)
{
    called = 0;
    Bool ok = impactVector(swapped, opcode, length, (const GLbyte *)packet);
    assert(ok == (expected != 0) && called == expected);
}

int
main(void)
{
    for (unsigned i = 0; i <= UINT16_MAX; ++i) {
        check(FALSE, 30, i, i == 16 ? 30 : 0);
        check(FALSE, 54, i, i == 12 ? 54 : 0);
        check(FALSE, 70, i, i == 16 ? 70 : 0);
        check(FALSE, i, 12, i == 54 ? 54 : 0);
        check(FALSE, i, 16, i == 30 || i == 70 ? (int)i : 0);
        check(TRUE, i, 12, 0);
        check(TRUE, i, 16, 0);
    }
    return 0;
}

/* Host-side test of the GLX fast path. The guest tests compare real GL
 * rendering with stock Xorg. Here we can exhaust the 16-bit lengths. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef int Bool;
typedef uint16_t CARD16;
typedef float GLfloat;
typedef uint32_t GLenum;
typedef signed char GLbyte;

enum { FALSE, TRUE };
#define GL_TRIANGLE_STRIP 5
enum {
    X_GLrop_Begin = 4, X_GLrop_End = 23, X_GLrop_Normal3fv = 30,
    X_GLrop_TexCoord2fv = 54, X_GLrop_Vertex3fv = 70
};
#define __GLX_RENDER_HDR_SIZE 4
#define GET_DISPATCH() (&called)
#define CALL_Begin(d, args) do { assert(!*(d) && (args) == 0x3f800000u); *(d) = 4; } while (0)
#define CALL_End(d, args) do { assert(!*(d)); *(d) = 23; } while (0)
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

/* Stand in for the private DRI extension. All inputs below contain 32-bit
 * words. The real GLX and Mesa modules are exercised by glx-materials. */
#define IMPACT_VERTEX_WORDS 11
struct impact_stream {
    unsigned (*submit)(void *, const uint32_t *, const uint32_t *,
                       const uint32_t *, unsigned);
    unsigned (*restart)(void *);
};
#include "impact-run.h"

static unsigned capacity, offered;
static const uint32_t *expected;

static unsigned
submit(void *dispatch, const uint32_t *tex, const uint32_t *normal,
       const uint32_t *position, unsigned count)
{
    assert(dispatch == GET_DISPATCH() && count && !offered);
    for (unsigned i = 0; i < count; ++i) {
        unsigned off = i * IMPACT_VERTEX_WORDS;
        assert(tex[off] == 10 + i && tex[off + 1] == 20 + i);
        assert(normal[off] == 30 + i && normal[off + 2] == 50 + i);
        assert(position[off] == 60 + i && position[off + 2] == 80 + i);
    }
    assert(position == expected + 8);
    offered = count;
    return count < capacity ? count : capacity;
}

static unsigned
restart(void *dispatch)
{
    assert(dispatch == GET_DISPATCH() && !called);
    ++called;
    return capacity;
}

static void
check_restart(void)
{
    uint32_t words[3] = {impactHeader(4, X_GLrop_End),
                         impactHeader(8, X_GLrop_Begin), GL_TRIANGLE_STRIP};
    const GLbyte *pc = (const GLbyte *)words;
    const struct impact_stream driver = { submit, restart };
    called = 0;
    capacity = 1;
    assert(!impactRestart(NULL, pc, 12));
    for (int i = -1; i < 12; ++i)
        assert(!impactRestart(&driver, pc, i));
    for (int i = 1; i < 4; ++i)
        assert(!impactRestart(&driver, pc + i, 12));
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 32; ++j) {
            words[i] ^= UINT32_C(1) << j;
            assert(!impactRestart(&driver, pc, 12));
            words[i] ^= UINT32_C(1) << j;
        }
    }
    assert(!called);
    for (capacity = 0; capacity < 2; ++capacity) {
        called = 0;
        assert(impactRestart(&driver, pc, 12) == (Bool)capacity && called == 1);
    }
    called = 0;
}

static void
check_runs(Bool texture_first)
{
    uint32_t words[3 * IMPACT_VERTEX_WORDS];
    const GLbyte *pc = (const GLbyte *)words;
    const struct impact_stream driver = { submit, restart };
    const unsigned tex = texture_first ? 0 : 4;
    const unsigned normal = texture_first ? 3 : 0;
    const CARD16 opcode = texture_first ? 54 : 30;
    const int stride = IMPACT_VERTEX_WORDS * sizeof(uint32_t);
    expected = words;
    for (unsigned i = 0; i < 3; ++i) {
        uint32_t *p = words + IMPACT_VERTEX_WORDS * i;
        const CARD16 t[] = {12, 54}, n[] = {16, 30}, v[] = {16, 70};
        memcpy(p + tex, t, 4);
        p[tex + 1] = 10 + i;
        p[tex + 2] = 20 + i;
        memcpy(p + normal, n, 4);
        memcpy(p + 7, v, 4);
        for (unsigned j = 0; j < 3; ++j) {
            p[normal + 1 + j] = 30 + i + j * 10;
            p[8 + j] = 60 + i + j * 10;
        }
    }

    for (int left = 0; left <= 3 * stride; ++left) {
        int next = left;
        offered = 0;
        capacity = 3;
        assert(!impactRun(NULL, pc, left, opcode, &next));
        assert(!impactRun(&driver, pc, left, 70, &next));
        assert(!impactRun(&driver, pc + 1, left, opcode, &next));
        assert(impactRun(&driver, pc, left, opcode, &next) == (unsigned)(left / stride));
        assert(offered == (unsigned)(left / stride));
        assert(next == left % stride);
    }
    /* A wrong length or opcode must leave that command with the standard
     * dispatcher, even when complete triples follow it. */
    const unsigned headers[] = {tex, normal, 7};
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned bit = 0; bit < 32; ++bit) {
            uint32_t *h = words + IMPACT_VERTEX_WORDS + headers[i];
            *h ^= UINT32_C(1) << bit;
            int next = 3 * stride;
            offered = 0;
            assert(impactRun(&driver, pc, 3 * stride, opcode, &next) == 1);
            assert(next == 2 * stride);
            assert(!impactRun(&driver, pc + stride, next, opcode, &next));
            *h ^= UINT32_C(1) << bit;
        }
    }
    for (capacity = 0; capacity < 3; ++capacity) {
        int next = 3 * stride;
        offered = 0;
        assert(impactRun(&driver, pc, 3 * stride, opcode, &next) == capacity);
        assert(offered == 3 && next == 0);
        assert(!impactRun(&driver, pc + stride, 2 * stride, opcode, &next));
    }
    expected = NULL;
}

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
    check_restart();
    check_runs(FALSE);
    check_runs(TRUE);
    for (unsigned i = 0; i <= UINT16_MAX; ++i) {
        check(FALSE, 4, i, i == 8 ? 4 : 0);
        check(FALSE, 23, i, i == 4 ? 23 : 0);
        check(FALSE, i, 8, i == 4 ? 4 : 0);
        check(FALSE, i, 4, i == 23 ? 23 : 0);
        check(TRUE, i, 4, 0);
        check(TRUE, i, 8, 0);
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

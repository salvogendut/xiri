/* Host differential tests for the exact Z32 span buffer and command stream.
 * No GL context, vendor assets or big-endian workstation required.
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

union fi { float f; uint32_t ui; };
struct tgsi_interp_coef { float a0[4], dadx[4], dady[4]; };

/* Same normalized rounding as NetBSD 11's MesaLib.old util/u_math.h. */
static unsigned
float_to_ubyte(float v)
{
    if (!(v > 0)) return 0;
    if (v >= 1) return 255;
    union fi value = { .f = v * (255.0f / 256.0f) + 32768.0f };
    return value.ui & 255;
}

#include "row-constant.h"
#include "row-visibility.h"
#include "row-queue.h"
#include "row-replay.h"
#include "row-compose.h"

static uint32_t seed = 0x2545a41d;
static uint32_t
next(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static float
unit(void)
{
    return (next() >> 8) * 0x1p-24f;
}

static float
quad(float a, float dx, float dy, unsigned x, unsigned y)
{
    float q = a + dx * (x & ~1u) + dy * (y & ~1u);
    switch ((x & 1) | ((y & 1) << 1)) {
    case 0: return q;
    case 1: return q + dx;
    case 2: return q + dy;
    default: return q + dx + dy;
    }
}

static void
test_colors(void)
{
    unsigned certified = 0;
    for (unsigned i = 0; i < 10000; ++i) {
        struct tgsi_interp_coef c = {0}, w = {0};
        unsigned width = 1 + next() % 129, height = 1 + next() % 49;
        w.a0[3] = 0.1f + unit();
        w.dadx[3] = unit() / width;
        w.dady[3] = (unit() - 0.25f) / height;
        for (unsigned k = 0; k < 4; ++k) {
            float ratio = i % 4 == 1 ? ((next() % 255) + 0.5f) / 255.0f : unit() * 1.4f - 0.2f;
            c.a0[k] = w.a0[3] * ratio;
            c.dadx[k] = w.dadx[3] * ratio;
            c.dady[k] = w.dady[3] * ratio;
        }
        if (i % 4 == 2) c.dadx[1] += unit() / width;
        if (i % 4 == 3) c.dady[0] += (unit() - 0.5f) * 0.00001f;
        uint32_t color;
        bool alpha = i & 1;
        unsigned dx = i & 1 ? 0 : next() % 1024, dy = i & 1 ? 0 : next() % 768;
        struct row_bounds box = {dx, dy, dx + width, dy + height};
        if (!row_constant(&c, &w, box, alpha, &color)) continue;
        certified++;
        for (unsigned y = 0; y < height; ++y) {
            for (unsigned x = 0; x < width; ++x) {
                float den = quad(w.a0[3], w.dadx[3], w.dady[3], x + dx, y + dy);
                uint32_t expected = 0;
                for (unsigned k = 0; k < (alpha ? 4u : 3u); ++k) {
                    float num = quad(c.a0[k], c.dadx[k], c.dady[k], x + dx, y + dy);
                    expected |= float_to_ubyte(num / den) << (8 * k);
                }
                assert(expected == color);
            }
        }
    }
    assert(certified > 3000 && certified < 7000);
    printf("%u certified color planes matched all samples\n", certified);
}

static void
test_depth(void)
{
    enum { W = 193, H = 17, PITCH = W + 5 };
    static struct row_visibility v, deferred;
    uint32_t expected[H][PITCH], actual[H][PITCH];
    uint32_t rgb[H][PITCH], mapped[H][PITCH], replay[H][W];
    const uint32_t clear = 0xff3571a3, mask = 0xffffff;
    unsigned comparisons = 0;
    assert(z32_from_float(NAN) == 0 && z32_from_float(-INFINITY) == 0);
    assert(z32_from_float(INFINITY) == UINT32_MAX);
    assert(z32_from_float(nextafterf(1, 2)) == UINT32_MAX);
    row_reset(&v, ROW_WIDTH, ROW_HEIGHT);
    unsigned ordinary = row_add_plane(&v, .5f, 0, 0);
    const float slopes[] = {INFINITY, NAN, -1.0f, 1.0f, -.024f, .024f};
    for (unsigned i = 0; i < sizeof(slopes) / sizeof(*slopes); ++i) {
        unsigned id = row_add_plane(&v, .25f, slopes[i], 0);
        assert(!row_order(&v.z[id], &v.z[ordinary], 0, ROW_WIDTH, ROW_HEIGHT - 1));
        assert(!row_order(&v.z[ordinary], &v.z[id], 0, ROW_WIDTH, ROW_HEIGHT - 1));
    }
    for (unsigned round = 0; round < 50; ++round) {
        row_reset(&v, W, H);
        row_reset(&deferred, W, H);
        memset(expected, 255, sizeof(expected));
        memset(actual, 255, sizeof(actual));
        memset(mapped, 0x5c, sizeof(mapped));
        memcpy(rgb, mapped, sizeof(mapped));
        for (unsigned y = 0; y < H; ++y)
            for (unsigned x = 0; x < W; ++x) {
                rgb[y][x] = clear;
                replay[y][x] = clear & mask;
            }
        float a = 0, dx = 0, dy = 0;
        for (unsigned i = 0; i < 1800; ++i) {
            unsigned x = next() % W, end = x + 1 + next() % (W - x), y = next() % H;
            if (i % 17 == 0) { x = 0; end = W; }
            switch (i % 9) {
            case 0: case 4:
                a = .45f + unit() * .1f;
                dx = (unit() - .5f) * .5f / W;
                dy = (unit() - .5f) * .2f / H;
                break;
            case 1: break; /* coincident, LEQUAL passes */
            case 2: a = nextafterf(a, 0); break;
            case 3: dx = -dx; break;
            case 5: a = nextafterf(a, 1); break;
            case 6: a = i % 2; dx = dy = 0; break;
            case 7: a = 0x1p-10f * unit(); dx = dy = 0; break;
            default: a = 0x1p-33f; dx = dy = 0; break;
            }
            unsigned plane = row_add_plane(&v, a, dx, dy);
            assert(row_add_plane(&deferred, a, dx, dy) == plane);
            assert(row_visible(&deferred, plane, x, end, y, NULL));
            const uint32_t solid = (i + 1) * 0x8531da13u;
            bool flat = i % 4 != 2;
            v.paint[plane] = (struct row_paint){solid, flat};
            struct row_hits hits;
            assert(row_visible(&v, plane, x, end, y, &hits));
            assert(!(hits.count & 1));
            unsigned hit = 0;
            for (unsigned j = x; j < end; ++j) {
                uint32_t z = (uint32_t)((double)quad(a, dx, dy, j, y) * UINT32_MAX);
                while (hit < hits.count && j >= hits.ends[hit]) ++hit;
                assert((z <= expected[y][j]) == (bool)(hit & 1));
                if (hit & 1) {
                    expected[y][j] = z;
                    rgb[y][j] = solid + (flat ? 0 : j * 0x112131u);
                    if (!flat) mapped[y][j] = rgb[y][j];
                }
                ++comparisons;
            }
            if (i % 79 == 0 || i == 1799) {
                row_resolve(&v, actual[0], PITCH);
                assert(!memcmp(expected, actual, sizeof(actual)));
                row_resolve(&deferred, actual[0], PITCH);
                assert(!memcmp(expected, actual, sizeof(actual)));
            }
        }
        struct newport_frame f = {.fifo = 1}, stream = {.fifo = 1};
        uint32_t before[H][PITCH];
        memcpy(before, mapped, sizeof(before));
        row_compose(&stream, &v, clear, mapped[0], PITCH, false);
        assert(!memcmp(before, mapped, sizeof(before)));
        row_compose(&f, &v, clear, mapped[0], PITCH, true);
        assert(!f.overflow && f.queued);
        assert(!stream.overflow && stream.queued == f.queued);
        assert(!memcmp(stream.commands, f.commands, f.queued * sizeof(*f.commands)));
        free(stream.commands);
        assert(!memcmp(rgb, mapped, sizeof(rgb)));
        for (unsigned i = 0; i < f.queued; ++i) {
            struct newport_row s = f.commands[i];
            unsigned x = s.xy >> 16, y = s.xy & 65535;
            for (unsigned j = x; j <= s.last >> 16; ++j)
                if (s.pattern & (0x80000000u >> ((j-x) & 31)))
                    replay[y][j] = s.color;
        }
        for (unsigned y = 0; y < H; ++y)
            for (unsigned x = 0; x < W; ++x)
                assert(replay[y][x] == (rgb[y][x] & mask));
        free(f.commands);
        struct row_hits hits;
        v.used = ROW_PIECES - 2;
        assert(!row_visible(&v, 1, 0, 100, 0, &hits));
        v.planes = ROW_PLANES - 1;
        assert(row_add_plane(&v, 1, 0, 0) == 0);
    }
    printf("%u Z32 visibility decisions and all resolved rows matched\n", comparisons);
}

static void
test_clear_gaps(void)
{
    /* A flat run and an interpolated run match the clear in RGB only.
     * The FIFO may skip them while the linear image retains their alpha. */
    static struct row_visibility v;
    struct newport_frame f = {.fifo = 1, .cleared = 1, .clear_rgb = 0xc3b2a1};
    uint32_t dst[24] = {0}, replay[24];
    const uint32_t clear = 0x44a1b2c3, painted = 0x77010203;
    row_reset(&v, 24, 1);
    const unsigned cut[] = {0, 5, 8, 12, 16, 20};
    for (unsigned i = 0; i < 5; ++i) {
        unsigned id = row_add_plane(&v, .5f, 0, 0);
        v.paint[id] = (struct row_paint){i == 1 ? 0x89a1b2c3 : painted, i != 3};
        assert(row_visible(&v, id, cut[i], cut[i+1], 0, NULL));
    }
    for (unsigned x = 12; x < 16; ++x)
        dst[x] = 0x91a1b2c3;
    row_compose(&f, &v, clear, dst, 24, true);
    assert(row_payload_valid(&f, 24, 1) && f.masked == 1 && f.queued == 1);
    assert(f.commands[0].pattern == 0xf8f0ffff);
    row_replay(replay, 24, 1, row_clear_color(&f), f.commands, f.queued);
    for (unsigned x = 0; x < 24; ++x) {
        uint32_t rgb = x < 5 ? painted : x < 8 ? 0x89a1b2c3 : x < 12 ? painted :
                       x < 16 ? 0x91a1b2c3 : x < 20 ? painted : clear;
        assert(dst[x] == rgb && replay[x] == (rgb & 0x00ffffffu));
    }
    free(f.commands);
}

static void
test_queue(void)
{
    enum { W = ROW_WIDTH, H = 11 };
    struct newport_frame f = {0};
    uint32_t expected[H][W] = {{0}}, actual[H][W] = {{0}};
    for (unsigned i = 0; i < 16000; ++i) {
        unsigned y = (i / 9) % H;
        unsigned a = next() % (W - 96);
        uint32_t rgb = next() & 0xf0f0f0;
        for (unsigned j = 0; j < 3; ++j) {
            unsigned b = a + (j == 2 ? 40 : next() % 12 + 1);
            row_emit(&f, a, b, y, rgb);
            for (unsigned x = a; x < b; ++x) expected[y][x] = rgb;
            a = b + next() % 12;
        }
    }
    assert(!f.overflow && f.masked && f.queued < 48000);
    f.fifo = f.cleared = 1;
    assert(row_payload_valid(&f, W, H));
    row_replay(actual[0], W, H, 0, f.commands, f.queued);
    assert(!memcmp(actual, expected, sizeof(actual)));
    printf("%u FIFO commands, including %u masks, matched ordered replay\n", f.queued, f.masked);
    while (!f.overflow) row_emit(&f, 0, 1, 0, 0xf0);
    assert(f.queued == NEWPORT_MAX_ROWS);
    assert(!row_payload_valid(&f, W, H));
    free(f.commands);
}

static void
test_bounds(void)
{
    struct newport_row s = {0, 31u << 16, 0x7f451c, 0xaaaaffff};
    struct newport_frame f = {.fifo = 1, .commands = &s, .allocated = 1,
        .queued = 1, .masked = 1, .cleared = 1, .clear_rgb = 0x1234ef};
    assert(row_clear_color(&f) == 0xef3412);
    assert(row_payload_valid(&f, 32, 1));
    assert(!row_payload_valid(&f, 31, 1));
    assert(!row_payload_valid(&f, 32, 0));
    s.last = 32u << 16;
    assert(!row_payload_valid(&f, 33, 1));
    s.last = 31u << 16;
    f.masked = 0;
    assert(!row_payload_valid(&f, 32, 1));
    s.pattern = UINT32_MAX;
    assert(row_payload_valid(&f, 32, 1));
    s.xy = 1;
    assert(!row_payload_valid(&f, 32, 2));
    s.xy = 32u << 16;
    assert(!row_payload_valid(&f, 33, 1));
    s.xy = 0;
    f.queued = 2;
    assert(!row_payload_valid(&f, 32, 1));
    f.queued = 1;
    f.skipped = 1;
    assert(!row_payload_valid(&f, 32, 1));
    f.skipped = 0;
    f.cleared = 0;
    assert(!row_payload_valid(&f, 32, 1));
    puts("FIFO rejection and mask boundaries passed");
}

int main(void)
{
    test_colors();
    test_depth();
    test_clear_gaps();
    test_queue();
    test_bounds();
    return 0;
}

/* VC2 display ID table for a single RGB444 window on an RGB888 desktop.
 * Input is the X server's canonical, screen-relative visible region. */
#ifndef NEWPORT_DISPLAY_TABLE_H
#define NEWPORT_DISPLAY_TABLE_H
#include <stdint.h>
#include <stddef.h>

struct did_box { int16_t x1, y1, x2, y2; };

/* REX3 mask 0 includes both endpoints. X boxes exclude the last one.
 * The XAA solid-fill and line setup programs this mask in screen
 * coordinates. Copies and readback can still need the source pixels.
 */
static inline int
newport_mask_excludes(unsigned mode, uint32_t mx, uint32_t my, struct did_box box)
{
    unsigned x = mx >> 16, y = my >> 16, right = mx & 65535, bottom = my & 65535;
    if ((mode & 31) != 1 || x > right || y > bottom || right >= 1280 || bottom >= 1024)
        return 0;
    return (int)x >= box.x2 || (int)y >= box.y2 ||
        (int)right < box.x1 || (int)bottom < box.y1;
}

/* Return the number of SRAM words or zero if the region cannot be encoded.
 * Output is private staging memory until the caller installs a complete table. */
static size_t
build_display_table(uint16_t *out, size_t capacity, unsigned base,
    int width, int height, const struct did_box *boxes, size_t count)
{
    size_t i = 0, pos;
    int previous_bottom = 0;

    if (width <= 0 || width >= 2047 || height <= 0 ||
        capacity < (size_t)height + 3 || base >= 32768 ||
        capacity > 32768 - base)
        return 0;
    pos = (size_t)height + 1;
    for (int y = 0; y < height; y++)
        out[y] = base + pos;
    out[height] = 0xffff;
    out[pos++] = 0;         /* An RGB888 background line, shared by every gap. */
    out[pos++] = 0xffe0;
    while (i < count) {
        const int top = boxes[i].y1, bottom = boxes[i].y2;
        int previous_right = -1;
        size_t start = pos;
        if (top < previous_bottom || bottom <= top || bottom > height)
            return 0;
        if (pos == capacity)
            return 0;
        out[pos++] = boxes[i].x1 == 0 ? 1 : 0;
        do {
            int left = boxes[i].x1, right = boxes[i].x2;
            if (left <= previous_right || right <= left || right > width ||
                boxes[i].y2 != bottom || capacity - pos <
                (size_t)((left != 0) + (right < width)))
                return 0;
            if (left)
                out[pos++] = (left << 5) | 1;
            if (right < width)
                out[pos++] = right << 5;
            previous_right = right;
            i++;
        } while (i < count && boxes[i].y1 == top);
        if (pos == capacity)
            return 0;
        out[pos++] = 0xffe0;
        for (int y = top; y < bottom; y++)
            out[y] = base + start;
        previous_bottom = bottom;
    }
    return pos;
}
#endif

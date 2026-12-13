/* Time the same recorded tilt under each renderer on the big-endian Indy. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <GL/gl.h>
#include <xcb/xcb.h>
#include <xcb/glx.h>

enum { WIDTH = 446, HEIGHT = 358, FRAMES = 8 };

static double
now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void
finish(xcb_connection_t *c, uint32_t tag)
{
    xcb_glx_finish_reply_t *r = xcb_glx_finish_reply(c, xcb_glx_finish(c, tag), NULL);
    if (!r) {
        fputs("GLX Finish failed\n", stderr);
        exit(1);
    }
    free(r);
    xcb_generic_event_t *ev;
    while ((ev = xcb_poll_for_event(c)) != NULL) {
        if (ev->response_type == 0) {
            xcb_generic_error_t *e = (xcb_generic_error_t *)ev;
            fprintf(stderr, "X error %u in %u/%u\n", e->error_code, e->major_code, e->minor_code);
            exit(1);
        }
        free(ev);
    }
}

static void
capture(xcb_connection_t *c, uint32_t tag, uint32_t format, uint32_t type, const char *path)
{
    xcb_glx_read_pixels_reply_t *r = xcb_glx_read_pixels_reply(c,
        xcb_glx_read_pixels(c, tag, 0, 0, WIDTH, HEIGHT, format, type, 0, 0), NULL);
    if (!r || xcb_glx_read_pixels_data_length(r) != WIDTH * HEIGHT * 4)
        exit(1);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(xcb_glx_read_pixels_data(r), 4, WIDTH * HEIGHT, f) != WIDTH * HEIGHT || fclose(f))
        exit(1);
    free(r);
}

static uint8_t
visual_depth(xcb_screen_t *screen, uint32_t visual)
{
    for (xcb_depth_iterator_t d = xcb_screen_allowed_depths_iterator(screen); d.rem; xcb_depth_next(&d)) {
        for (xcb_visualtype_iterator_t v = xcb_depth_visuals_iterator(d.data); v.rem; xcb_visualtype_next(&v)) {
            if (v.data->visual_id == visual)
                return d.data->depth;
        }
    }
    return 0;
}

static int
replay(FILE *f, xcb_connection_t *c, uint32_t tag, uint32_t window)
{
    static uint32_t payload[16384];
    long repeat = -1;
    double start = 0;
    int frames = 0;
    uint32_t header[2];
    while (fread(header, sizeof(header), 1, f) == 1) {
        uint32_t op = header[0], len = header[1];
        if (len > sizeof(payload) || len % 4 || fread(payload, 1, len, f) != len)
            return 1;
        switch (op) {
        case 0:  /* Start of the selected frame */
            if (len || repeat >= 0)
                return 1;
            finish(c, tag);
            repeat = ftell(f);
            if (repeat < 0)
                return 1;
            start = now();
            break;
        case XCB_GLX_RENDER:
            xcb_glx_render(c, tag, len, (uint8_t *)payload);
            break;
        case XCB_GLX_NEW_LIST:
            if (len != 8 || repeat >= 0)
                return 1;
            xcb_glx_new_list(c, tag, payload[0], payload[1]);
            break;
        case XCB_GLX_END_LIST:
            if (len || repeat >= 0)
                return 1;
            xcb_glx_end_list(c, tag);
            break;
        case XCB_GLX_DELETE_LISTS:
            if (len != 8 || repeat >= 0)
                return 1;
            xcb_glx_delete_lists(c, tag, payload[0], payload[1]);
            break;
        case XCB_GLX_GEN_LISTS: {
            if (len != 4 || repeat >= 0)
                return 1;
            xcb_glx_gen_lists_reply_t *g = xcb_glx_gen_lists_reply(c, xcb_glx_gen_lists(c, tag, payload[0]), NULL);
            if (!g || !g->ret_val)
                return 1;
            free(g);
            break;
        }
        case XCB_GLX_SWAP_BUFFERS: {
            if (len)
                return 1;
            if (repeat < 0) {
                xcb_glx_swap_buffers(c, tag, window);
                break;
            }
            finish(c, tag);
            double drawn = now() - start;
            if (frames == 0) {
                /* GLX Render command ReadBuffer(GL_BACK) in Indy byte order. */
                const uint32_t readback[] = {(8U << 16) | 171U, GL_BACK};
                xcb_glx_render(c, tag, sizeof(readback), (const uint8_t *)readback);
                capture(c, tag, GL_RGBA, GL_UNSIGNED_BYTE, "tilt.rgba");
                capture(c, tag, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, "tilt.z");
            }
            double swap_start = now();
            xcb_glx_swap_buffers(c, tag, window);
            finish(c, tag);
            printf("frame %d draw %.1f swap %.1f ms\n", frames, drawn * 1000, (now() - swap_start) * 1000);
            if (++frames == FRAMES)
                return 0;
            if (fseek(f, repeat, SEEK_SET))
                return 1;
            start = now();
            break;
        }
        default:
            return 1;
        }
    }
    return 1;
}

int
main(int argc, char **argv)
{
    uint32_t visual;
    const uint16_t endian = 1;
    if (argc != 2 || *(const uint8_t *)&endian) {
        fputs("Run maze-replay FRAME on a big-endian Indy\n", stderr);
        return 1;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f || fread(&visual, sizeof(visual), 1, f) != 1)
        return 1;
    int screenno;
    xcb_connection_t *c = xcb_connect(NULL, &screenno);
    if (xcb_connection_has_error(c) || screenno != 0)
        return 1;
    xcb_screen_t *s = xcb_setup_roots_iterator(xcb_get_setup(c)).data;
    uint8_t depth = visual_depth(s, visual);
    if (!depth)
        return 1;
    uint32_t cmap = xcb_generate_id(c), window = xcb_generate_id(c), ctx = xcb_generate_id(c);
    xcb_create_colormap(c, XCB_COLORMAP_ALLOC_NONE, cmap, s->root, visual);
    uint32_t attrs[] = {0, 1, cmap};
    xcb_create_window(c, depth, window, s->root, 5, 5, WIDTH, HEIGHT, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT,
                      visual, XCB_CW_BORDER_PIXEL | XCB_CW_OVERRIDE_REDIRECT | XCB_CW_COLORMAP, attrs);
    xcb_map_window(c, window);
    xcb_glx_create_context(c, ctx, visual, screenno, 0, 0);
    xcb_glx_make_current_reply_t *r = xcb_glx_make_current_reply(c,
        xcb_glx_make_current(c, window, ctx, 0), NULL);
    if (!r)
        return 1;
    uint32_t tag = r->context_tag;
    free(r);
    int status = replay(f, c, tag, window);
    free(xcb_glx_make_current_reply(c, xcb_glx_make_current(c, 0, 0, tag), NULL));
    xcb_glx_destroy_context(c, ctx);
    xcb_flush(c);
    xcb_disconnect(c);
    fclose(f);
    return status;
}

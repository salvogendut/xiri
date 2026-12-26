/* Native o32 regression for the IP30 wsdisplay frame ioctl. */
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <dev/wscons/wsconsio.h>
#include <sys/wait.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <sha2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "hq4io.h"

#define ONE 0x3f800000U
#define HALF 0x3f000000U
#define NEG 0x80000000U
#define WIDTH 1280
#define HEIGHT 1024
#define SIZE (WIDTH * HEIGHT * 4)
#define REJECT(code) do { \
	if (ioctl(fd, HQ4IO_PRESENT, &f) != -1 || errno != (code)) \
		errx(1, "unexpected result at line %d, errno %d", __LINE__, errno); \
} while (0)

static struct hq4_vertex scene[] = {
	{{NEG|HALF, NEG|HALF, NEG|HALF}, {0, 0, ONE}},
	{{HALF, NEG|HALF, NEG|HALF}, {0, 0, ONE}},
	{{0, HALF, NEG|HALF}, {0, 0, ONE}},
	{{NEG|ONE, NEG|ONE, HALF}, {ONE, 0, 0}},
	{{ONE, NEG|ONE, HALF}, {ONE, 0, 0}},
	{{0, ONE, HALF}, {ONE, 0, 0}},
};

static void
acknowledge(void)
{
	char input[24];

	if (!fgets(input, sizeof(input), stdin))
		errx(1, "no acknowledgement");
}

static void
capture(const uint32_t *fb, const struct hq4_frame *f, int n)
{
	char digest[SHA256_DIGEST_STRING_LENGTH];
	printf("FRAME %d %08x %08x %08x %s\n", n, fb[f->y * WIDTH + f->x],
	    fb[(f->y + f->height / 2) * WIDTH + f->x + f->width / 2],
	    fb[(f->y + f->height - 1) * WIDTH + f->x + f->width / 2],
	    SHA256_Data((const uint8_t *)fb, SIZE, digest));
	acknowledge();
}

/* Each channel except the last image repeats its high nibble. The
 * complete scene occupies 7.5 MiB as RGBA8 and fits in 4 MiB of TRAM
 * only when those exact channels can be stored in four bits. */
static void
large_scene(int fd, uint32_t *fb)
{
	struct hq4_vertex v[32 * 6];
	struct hq4_material m[32 * 2] = { 0 };
	struct hq4_scene p = {
		.frame = {
			.vertices = (uintptr_t)v, .version = HQ4_SCENE_VERSION,
			.triangles = 64, .x = WIDTH - 413, .y = HEIGHT - 239,
			.width = 413, .height = 239, .depth = HQ4_DEPTH_LEQUAL,
		},
		.materials = (uintptr_t)m,
	};
	uint32_t *pixels = malloc(4 * HQ4_SCENE_TEXELS);
	if (!pixels)
		err(1, "scene textures");
	unsigned off = 0;
	for (unsigned i = 0; i < 32; ++i) {
		const unsigned w = i == 0 ? 1024 : i == 1 ? 512 : i < 28 ? 256 : 128;
		const unsigned h = w == 256 ? 256 : 128;
		p.textures[i] = (struct hq4_texture){
			(uintptr_t)(pixels + off), w, h, HQ4_FILTER_NEAREST
		};
		const uint32_t c = i == 31 ? 0x7d36baff :
		    ((i % 16) << 24 | (i / 16) << 16 | (15 - i % 16) << 8) * 17 + 255;
		for (unsigned j = 0; j < w*h; j++)
			pixels[off++] = c;
		if (i == 31)
			pixels[off - w*h + 64*w + 64] = 0xc13e87ff;
		for (unsigned j = 0; j < 2; j++) {
			unsigned t = 2*i + j;
			m[t].texture = i + 1;
			for (unsigned k = 0; k < 3; k++) {
				unsigned r = j + (k == 2 ? k : k ^ j);
				union { float f; uint32_t u; } x = {
					.f = (i + r/2) / 16.f - 1
				};
				v[3*t+k] = (struct hq4_vertex){
					{ x.u, r & 1 ? HALF : NEG|HALF, 0 },
					{ ONE, ONE, ONE }
				};
				m[t].alpha[k] = ONE;
				/* Aim at the texel centre, away from a nearest
				 * sampling boundary, for the single-texel edit. */
				m[t].stq[k][0] = m[t].stq[k][1] =
				    i == 31 ? 0x3f010000 : HALF;
				m[t].stq[k][2] = ONE;
			}
		}
	}
#define BAD_SCENE(code) do { \
	if (ioctl(fd, HQ4IO_SCENE, &p) != -1 || errno != (code)) \
		errx(1, "bad scene at line %d, errno %d", __LINE__, errno); \
} while (0)
	p.frame.version = HQ4_MATERIAL_VERSION;
	BAD_SCENE(EINVAL);
	p.frame.version = HQ4_SCENE_VERSION;
	p.frame.triangles = HQ4_SCENE_TRIANGLES + 1;
	BAD_SCENE(EINVAL);
	p.frame.triangles = 64;
	p.textures[0].height = 256;
	BAD_SCENE(EINVAL);
	p.textures[0].height = 128;
	for (unsigned i = 2; i < 5; i++)
		p.textures[i].height = 512;
	BAD_SCENE(E2BIG);
	for (unsigned i = 2; i < 5; i++)
		p.textures[i].height = 256;
	m[0].texture = 33;
	BAD_SCENE(EINVAL);
	m[0].texture = 1;
	/* One inexact channel in each image makes the layout impossible. */
	for (unsigned i = 0; i < 32; i++)
		*(uint32_t *)(uintptr_t)p.textures[i].texels ^= 1;
	BAD_SCENE(E2BIG);
	for (unsigned i = 0; i < 32; i++)
		*(uint32_t *)(uintptr_t)p.textures[i].texels ^= 1;
	if (ioctl(fd, HQ4IO_SCENE, &p))
		err(1, "large scene");
	capture(fb, &p.frame, 10);

	/* A failed copy near the end must leave the entire old layout
	 * usable. Repeat the scene, then change just the sampled texel
	 * of the last image without changing its address or dimensions. */
	uint64_t last = p.textures[31].texels;
	p.textures[31].texels = 1;
	BAD_SCENE(EFAULT);
	p.textures[31].texels = last;
#undef BAD_SCENE
	if (ioctl(fd, HQ4IO_SCENE, &p))
		err(1, "repeated scene");
	uint32_t *texels = (uint32_t *)(uintptr_t)last;
	texels[64 * 128 + 64] = 0x1af347ff;
	if (ioctl(fd, HQ4IO_SCENE, &p))
		err(1, "changed texel");
	capture(fb, &p.frame, 11);

	/* Expanding the second image to RGBA8 moves every following
	 * image. Only the first slot can stay resident in either direction. */
	for (int i = 12; i <= 13; i++) {
		*(uint32_t *)(uintptr_t)p.textures[1].texels ^= 1;
		if (ioctl(fd, HQ4IO_SCENE, &p))
			err(1, "relocated scene");
		capture(fb, &p.frame, i);
	}
	free(pixels);
}

static void
black_window(int fd, uint32_t *fb)
{
	/* Odd stride at the lower right, with untouched pixels on two sides.
	 * Moving the triangle must also erase the parts that it vacated. */
	struct hq4_vertex tri[] = { scene[0], scene[1], scene[2] };
	struct hq4_frame f = {
		.vertices = (uintptr_t)tri, .version = HQ4_FRAME_VERSION,
		.triangles = 1, .x = WIDTH - 413, .y = HEIGHT - 239,
		.width = 413, .height = 239, .depth = HQ4_DEPTH_LEQUAL,
	};
	for (unsigned i = 0; i < 3; i++)
		for (unsigned j = 0; j < 3; j++)
			tri[i].rgb[j] = ONE;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "black clear");
	capture(fb, &f, 7);
	tri[0].xyz[0] = 0;
	tri[1].xyz[0] = ONE;
	tri[2].xyz[0] = HALF;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "move triangle");
	capture(fb, &f, 8);

	/* Reuse the page from frame 7. Its centre must now be black. Then
	 * put a 2D pixel outside both footprints and force page recovery.
	 * The entire screen must match frame 8 on both swaps. */
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "reuse black page");
	capture(fb, &f, 14);
	fb[f.y * WIDTH + f.x] = 0xffffff;
	usleep(300000);
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "recover black page");
	capture(fb, &f, 15);

	/* Consecutive triangles share two vertices. At x=0 both the position
	 * and colour still match, but the texture coordinates change. */
	static const uint32_t x[] = { NEG|ONE, NEG|HALF, 0, HALF, ONE };
	static const uint32_t pixels[] = {
		0xff0000ff, 0x0000ffff, 0xff0000ff, 0x0000ffff
	};
	struct hq4_vertex v[24];
	struct hq4_material m[8] = { 0 };
	struct hq4_material_frame p = { .frame = f, .materials = (uintptr_t)m };
	p.frame.version = HQ4_MATERIAL_VERSION;
	p.frame.triangles = 8;
	p.frame.vertices = (uintptr_t)v;
	p.textures[0] = (struct hq4_texture){
		(uintptr_t)pixels, 2, 2, HQ4_FILTER_NEAREST
	};
	for (unsigned i = 0; i < 8; i++) {
		m[i].texture = 1;
		for (unsigned k = 0; k < 3; k++) {
			unsigned j = i + (k == 2 ? k : k ^ (i & 1));
			v[3*i+k] = (struct hq4_vertex){
				{ x[j/2], j & 1 ? HALF : NEG|HALF, 0 },
				{ ONE, ONE, ONE }
			};
			m[i].alpha[k] = ONE;
			m[i].stq[k][0] = i < 4 ? 0x3e800000 : 0x3f400000;
			m[i].stq[k][1] = HALF;
			m[i].stq[k][2] = ONE;
		}
	}
	if (ioctl(fd, HQ4IO_MATERIALS, &p)) {
		if (errno != EOPNOTSUPP)
			err(1, "strip with texture seam");
	} else {
		capture(fb, &f, 9);
		/* Version 2 uses RGBA8, version 3 can represent this exact
		 * texture in RGBA4. Compare the entire framebuffer. */
		struct hq4_scene q = { .frame = p.frame, .materials = p.materials };
		q.frame.version = HQ4_SCENE_VERSION;
		q.textures[0] = p.textures[0];
		char a[SHA256_DIGEST_STRING_LENGTH], b[SHA256_DIGEST_STRING_LENGTH];
		SHA256_Data((const uint8_t *)fb, SIZE, a);
		if (ioctl(fd, HQ4IO_SCENE, &q))
			err(1, "compact scene");
		SHA256_Data((const uint8_t *)fb, SIZE, b);
		if (strcmp(a, b))
			errx(1, "compact scene mismatch");
		large_scene(fd, fb);
	}
}

static void
materials(int fd, uint32_t *fb, const struct hq4_frame *f)
{
	struct hq4_material m[2] = {
		{ .flags = HQ4_KEEP_Z, .alpha = {ONE, ONE, ONE} },
		{ .flags = HQ4_SRC_ALPHA, .alpha = {HALF, HALF, HALF} },
	};
	struct hq4_material_frame p = { .frame = *f, .materials = (uintptr_t)m };
	uint32_t image[16], other[8];
	struct hq4_texture *t = p.textures;
#define BAD(code) do { \
	if (ioctl(fd, HQ4IO_MATERIALS, &p) != -1 || errno != (code)) \
		errx(1, "bad material at line %d, errno %d", __LINE__, errno); \
} while (0)
	BAD(EINVAL);
	p.frame.version = HQ4_MATERIAL_VERSION;
	p.materials = 0; BAD(EFAULT); p.materials = (uintptr_t)m;
	m[1].flags |= 4; BAD(EINVAL); m[1].flags = HQ4_SRC_ALPHA;
	m[1].alpha[0] = 0x7fc00000; BAD(EINVAL); m[1].alpha[0] = HALF;
	m[0].texture = HQ4_MAX_TEXTURES + 1; BAD(EINVAL); m[0].texture = 0;
	if (ioctl(fd, HQ4IO_MATERIALS, &p))
		err(1, "source alpha");
	capture(fb, f, 4);

	for (unsigned i = 0; i < 16; ++i)
		image[i] = ((i % 4) << 30) | ((i / 4) << 22) | 0xa5ff;
	for (unsigned i = 0; i < 8; ++i)
		other[i] = 0xff8040ff;
	for (unsigned i = 0; i < 2; i++) {
		m[i].flags = 0;
		m[i].texture = i + 1;
		for (unsigned k = 0; k < 3; k++) {
			for (unsigned j = 0; j < 3; j++)
				scene[3*i+k].rgb[j] = ONE;
			m[i].stq[k][0] = 0x3f200000; /* 0.625 */
			m[i].stq[k][1] = 0x3ec00000; /* 0.375 */
			m[i].stq[k][2] = ONE;
		}
	}
	BAD(EINVAL);	/* missing textures */
	t[0] = (struct hq4_texture){(uintptr_t)image, 3, 4, HQ4_FILTER_NEAREST};
	BAD(EINVAL);
	t[0].width = HQ4_MAX_SIDE * 2; BAD(EINVAL); t[0].width = 4;
	t[0].filter = 2; BAD(EINVAL); t[0].filter = HQ4_FILTER_NEAREST;
	t[1] = (struct hq4_texture){(uintptr_t)other, 2, 4, HQ4_FILTER_LINEAR};
	if (ioctl(fd, HQ4IO_MATERIALS, &p)) {
		if (errno != EOPNOTSUPP)
			err(1, "texture upload");
		puts("HQ4_TRAM 0");
	} else {
		puts("HQ4_TRAM 1");
		capture(fb, f, 5);
		m[0].stq[0][2] = 0; BAD(EINVAL); m[0].stq[0][2] = ONE;
		m[1].stq[2][1] = 0xff800000; BAD(EINVAL);
		m[1].stq[2][1] = 0;
		t[1].texels = 1; BAD(EFAULT);
	}
#undef BAD
	/* No texture or blend state can leak into the next legacy frame. */
	if (ioctl(fd, HQ4IO_PRESENT, f))
		err(1, "legacy frame");
	capture(fb, f, 6);
}

/* The first triangle is now an object. Leave the far one projected.
 * With identity transforms and a blue directional light the entire
 * display must match the next, legacy submission exactly. */
static void
lighting(int fd, uint32_t *fb, const struct hq4_frame *f)
{
	struct hq4_vertex v[6];
	struct hq4_material m[2] = { 0 };
	struct hq4_lighting l = { .shininess = ONE };
	struct hq4_lit_scene p = {
		.scene.frame = *f, .scene.materials = (uintptr_t)m,
		.lighting = (uintptr_t)&l, .count = 1,
	};
	p.scene.frame.version = HQ4_LIT_VERSION;
	p.scene.frame.vertices = (uintptr_t)v;
	memcpy(v, scene, sizeof(v));
	for (unsigned i = 0; i < 4; i++)
		l.view[i * 5] = l.projection[i * 5] = ONE;
	l.source[0].position[2] = l.source[1].position[2] = ONE;
	l.source[0].diffuse[2] = ONE;
	m[0].flags = HQ4_LIT;
	m[0].texture = 1;
	for (unsigned i = 0; i < 3; i++) {
		memcpy(v[i].rgb, v[i].xyz, sizeof(v[i].rgb));
		v[i].xyz[0] = v[i].xyz[2] = 0;
		m[0].stq[i][2] = ONE;
		m[0].alpha[i] = m[1].alpha[i] = ONE;
	}
#define BAD_LIGHT(code) do { \
	if (ioctl(fd, HQ4IO_LIT, &p) != -1 || errno != (code)) \
		errx(1, "bad light at line %d, errno %d", __LINE__, errno); \
} while (0)
	p.scene.frame.version = HQ4_SCENE_VERSION;
	BAD_LIGHT(EINVAL);
	if (ioctl(fd, HQ4IO_SCENE, &p.scene) != -1 || errno != EINVAL)
		errx(1, "version 3 accepted a lighting record");
	p.scene.frame.version = HQ4_LIT_VERSION;
	p.count = 0; BAD_LIGHT(EINVAL);
	p.count = HQ4_MAX_LIGHTING + 1; BAD_LIGHT(EINVAL); p.count = 1;
	p.reserved = 1; BAD_LIGHT(EINVAL); p.reserved = 0;
	p.lighting = 1; BAD_LIGHT(EFAULT); p.lighting = (uintptr_t)&l;
	m[0].texture = 0; BAD_LIGHT(EINVAL);
	m[0].texture = 2; BAD_LIGHT(EINVAL); m[0].texture = 1;
	m[0].flags |= HQ4_SRC_ALPHA; BAD_LIGHT(EINVAL); m[0].flags = HQ4_LIT;
	m[0].alpha[0] = HALF; BAD_LIGHT(EINVAL); m[0].alpha[0] = ONE;
	m[0].stq[1][1] = 0x7f800000; BAD_LIGHT(EINVAL); m[0].stq[1][1] = 0;
	v[0].rgb[0] = 0x7fc00000; BAD_LIGHT(EINVAL); v[0].rgb[0] = NEG|HALF;
	v[2].xyz[1] = ONE + 1; BAD_LIGHT(EINVAL); v[2].xyz[1] = HALF;
	v[4].rgb[1] = ONE + 1; BAD_LIGHT(EINVAL); v[4].rgb[1] = 0;
	l.view[1] = 0xff800000; BAD_LIGHT(EINVAL); l.view[1] = 0;
	l.projection[2] = 0x47800001; BAD_LIGHT(EINVAL); l.projection[2] = 0;
	l.source[1].ambient[0] = NEG|ONE; BAD_LIGHT(EINVAL);
	l.source[1].ambient[0] = 0;
	l.shininess = 0x43000001; BAD_LIGHT(EINVAL); l.shininess = ONE;
#undef BAD_LIGHT
	if (ioctl(fd, HQ4IO_LIT, &p) || p.generation)
		err(1, "lit object without textures");
	capture(fb, f, 16);
}

/* Install two aliases before the swap. A first access that writes a
 * single pixel must preserve the rest of the window and its neighbours. */
static void
resident_window(int fd, uint32_t *fb)
{
	struct hq4_frame f = {
		.vertices = (uintptr_t)scene,
		.version = HQ4_FRAME_VERSION | HQ4_FRAME_DEFER,
		.triangles = 1, .x = 117, .y = 203, .width = 413, .height = 239,
		.clear = { 0, ONE, 0 }, .depth = HQ4_DEPTH_LEQUAL,
	};
	unsigned first = f.y * WIDTH + f.x;
	volatile uint32_t *original = fb;
	void *map = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED)
		err(1, "alias");
	volatile uint32_t *alias = map;
	original[first - 1] = 0x12579b;
	alias[first] = 0xabcdef;
	usleep(300000);
	f.version |= 0x40000000;
	REJECT(EINVAL);
	f.version &= ~0x40000000;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "deferred swap");
	alias[first + 1] = 0xffbb33;
	if (original[first] != 0xff00 || original[first + 1] != 0xffbb33 ||
	    original[first - 1] != 0x12579b)
		errx(1, "partial write through alias");
	/*
	 * Leave the rest of the GE window unread. Alternate mappings on
	 * the last page, waiting for scanout between stores. A full digest
	 * here would first fault in the entire window and mask lost writes.
	 */
	const unsigned last = WIDTH * HEIGHT - 1;
	uint32_t saved = original[last];
	usleep(300000);
	for (unsigned i = 0; i < 3; i++) {
		volatile uint32_t *p = i == 1 ? alias : original;
		p[last] = 0x184062 + i * 0x302010;
		printf("HQ4_STORE %u\n", i);
		acknowledge();
	}
	alias[last] = saved;
	capture(fb, &f, 17);

	/* Replace the window without reading it, then draw elsewhere.
	 * Moving must preserve the latest contents of the old rectangle. */
	f.clear[0] = ONE;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "unread swap");
	f.x = WIDTH - f.width;
	f.y = HEIGHT - f.height;
	f.clear[1] = 0;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "move unread window");
	if (alias[first] != 0xffff00 || original[first + 1] != 0xffff00 ||
	    alias[f.y * WIDTH + f.x] != 0xff0000)
		errx(1, "stale window after move");
	capture(fb, &f, 18);
	/* Leave a final unread swap for the console handoff. */
	if (ioctl(fd, HQ4IO_PRESENT, &f) || munmap(map, SIZE))
		err(1, "last swap");
}

static void
check_cursor(int fd)
{
	struct wsdisplay_curpos limit, pos = { 18, 30 }, got;
	struct wsdisplay_cursor c = {
		.which = WSDISPLAY_CURSOR_DOCMAP | WSDISPLAY_CURSOR_DOPOS,
		.cmap = { .index = 1, .count = 2 },
		.pos = { 51, 82 },
	};
	if (ioctl(fd, WSDISPLAYIO_GCURMAX, &limit) ||
	    limit.x != 32 || limit.y != 32)
		errx(1, "wrong VC3 cursor dimensions");
	if (ioctl(fd, WSDISPLAYIO_SCURPOS, &pos))
		err(1, "set cursor position");
	if (ioctl(fd, WSDISPLAYIO_SCURSOR, &c) != -1 || errno != EINVAL)
		errx(1, "accepted out-of-range palette");
	c.which = WSDISPLAY_CURSOR_DOSHAPE | WSDISPLAY_CURSOR_DOPOS;
	c.size = limit;
	c.size.y++;
	if (ioctl(fd, WSDISPLAYIO_SCURSOR, &c) != -1 || errno != EINVAL)
		errx(1, "accepted oversized cursor");
	c.size = limit;
	c.image = c.mask = (void *)1;
	if (ioctl(fd, WSDISPLAYIO_SCURSOR, &c) != -1 || errno != EFAULT)
		errx(1, "accepted invalid cursor data");
	if (ioctl(fd, WSDISPLAYIO_GCURPOS, &got) || got.x != pos.x || got.y != pos.y)
		errx(1, "cursor moved on failed update");
}

#ifdef HQ4_LIST_VERSION
static void
submit_list(int fd, volatile uint32_t *fb, struct hq4_list_scene *p,
    uint32_t expected, int line)
{
	struct hq4_frame *f = &p->lit.scene.frame;
	uint64_t cookie = p->compiled;

	if (ioctl(fd, HQ4IO_LISTS, p))
		err(1, "list at line %d", line);
	if (!p->compiled || (cookie && p->compiled != cookie))
		errx(1, "bad list generation at line %d", line);
	/* A first read through the mapping must retire a deferred flip. */
	uint32_t pixel = fb[(f->y + f->height / 2) * WIDTH + f->x + f->width / 2];
	if (pixel != expected)
		errx(1, "list at line %d gave %#x, expected %#x", line, pixel, expected);
}

static void
lists(int fd, uint32_t *fb, struct hq4_frame f)
{
	struct hq4_lighting l = { .shininess = ONE };
	struct hq4_object_vertex v[3] = { 0 };
	struct hq4_mapped_vertex t[3] = { 0 };
	struct hq4_list_run r[2] = {{
		.count = 1, .light = 1, .flags = HQ4_LIST_CCW,
		.low = NEG | ONE, .high = ONE,
	}};
	struct hq4_material m = { .alpha = {ONE, ONE, ONE} };
	struct hq4_vertex red[3];
	const uint32_t green = 0xff00, blue = 0xff, white = 0xffffffff;
	uint32_t image[4] = { white, white, white, white };

	uint32_t caps = 0;
	if (ioctl(fd, HQ4IO_CAPS, &caps))
		err(1, "get HQ4 capabilities");
	if (!(caps & HQ4_CAP_LISTS))
		errx(1, "display-list DMA unavailable");
	f.version = HQ4_LIST_VERSION;
	f.vertices = (uintptr_t)red;
	f.triangles = 0;
	struct hq4_list_scene p = {
		.lit.scene.frame = f, .lit.scene.materials = (uintptr_t)&m,
		.lit.lighting = (uintptr_t)&l, .lit.count = 1,
		.runs = (uintptr_t)r, .nruns = 1,
		.objects = (uintptr_t)v, .triangles = 1,
	};
	for (unsigned i = 0; i < 4; i++)
		l.view[i * 5] = l.projection[i * 5] = ONE;
	l.source[0].position[2] = l.source[1].position[2] = ONE;
	l.source[0].diffuse[2] = ONE;
	for (unsigned i = 0; i < 3; i++) {
		memcpy(v[i].xyz, scene[i].xyz, sizeof(v[i].xyz));
		v[i].normal[2] = ONE;
		t[i].v = v[i];
		t[i].stq[2] = ONE;
		red[i] = scene[i];
		red[i].rgb[2] = 0;
		red[i].rgb[0] = ONE;
	}
#define BAD(code) do { \
	if (ioctl(fd, HQ4IO_LISTS, &p) != -1 || errno != (code)) \
		errx(1, "bad list at line %d, errno %d", __LINE__, errno); \
} while (0)
#define SHOW(rgb) submit_list(fd, fb, &p, (rgb), __LINE__)
	p.lit.scene.frame.version = HQ4_LIT_VERSION; BAD(EINVAL);
	p.lit.scene.frame.version = HQ4_LIST_VERSION;
	p.reserved = 1; BAD(EINVAL); p.reserved = 0;
	p.nruns = 0; BAD(EINVAL);
	p.nruns = HQ4_LIST_RUNS + 1; BAD(EINVAL); p.nruns = 1;
	p.triangles = HQ4_LIST_TRIANGLES + 1; BAD(EINVAL); p.triangles = 1;
	p.textured = HQ4_LIST_TEXTRIANGLES + 1; BAD(EINVAL); p.textured = 0;
	/* Overlapping valid ranges can still exceed the replay budget.
	 * Check the budget before copying either full vertex array. */
	p.objects = 1;
	p.nruns = 2;
	p.triangles = r[0].count = HQ4_LIST_TRIANGLES;
	r[1] = r[0];
	r[1].count = HQ4_LIST_REPLAY - p.triangles + 1;
	BAD(EINVAL);
	r[1].count--;
	BAD(EFAULT);
	p.nruns = p.triangles = r[0].count = 1;
	p.runs = 1; BAD(EFAULT); p.runs = (uintptr_t)r;
	p.objects = 1; BAD(EFAULT); p.objects = (uintptr_t)v;
	v[2].normal[2] = 0x7fc00000; BAD(EINVAL); v[2].normal[2] = ONE;
	r->count = 0; BAD(EINVAL);
	r->count = UINT32_MAX; BAD(EINVAL); r->count = 1;
	r->first = UINT32_MAX; BAD(EINVAL); r->first = 0;
	r->light = 0; BAD(EINVAL); r->light = 1;
	r->texture = 1; BAD(EINVAL); r->texture = 0;
	r->low = 0x7f800000; BAD(EINVAL); r->low = NEG | ONE;
	r->flags = HQ4_LIST_OPEN | HQ4_LIST_TWO_SIDE; BAD(EINVAL);
	r->flags = HQ4_LIST_CCW;
	r->before = 1; BAD(EINVAL);
	p.lit.scene.frame.triangles = 1;
	p.nruns = 2; r[1] = r[0]; r[1].before = 0; BAD(EINVAL);
	p.nruns = 1; r->before = 0;
	p.lit.scene.frame.triangles = 0;
	SHOW(blue);
	uint64_t cookie = p.compiled;
	p.objects = 1;		/* hits cannot read the original arrays */
	p.lit.scene.frame.version |= HQ4_FRAME_DEFER;
	l.view[12] = HALF;
	SHOW(green);
	l.view[12] = 0;
	l.source[0].diffuse[2] = 0;
	SHOW(0);
	l.source[0].diffuse[2] = ONE;
	r->flags = 0;
	SHOW(green);		/* cull the CCW triangle */
	r->flags = HQ4_LIST_OPEN;
	SHOW(blue);
	r->flags = HQ4_LIST_TWO_SIDE;
	SHOW(0);		/* the back face lights with -N */
	r->flags = HQ4_LIST_CCW;
	p.lit.scene.frame.triangles = 1;
	SHOW(0xff0000);		/* equal depth, ordinary triangle last */
	r->before = 1;
	SHOW(blue);
	p.lit.scene.frame.triangles = 0;
	r->before = 0;
	p.compiled = 0;
	p.objects = (uintptr_t)v;
	SHOW(blue);
	uint64_t fresh = p.compiled;
	p.compiled = cookie; BAD(ESTALE);
	p.compiled = fresh;
	p.triangles++; BAD(ESTALE); p.triangles--;
	p.compiled = 0;
	p.triangles = 0;
	p.textured = 1;
	p.mapped = (uintptr_t)t;
	r->texture = 1;
	t[1].stq[2] = 0; BAD(EINVAL);
	t[1].stq[2] = ONE;
	BAD(EINVAL);		/* missing image */
	p.lit.scene.textures[0] = (struct hq4_texture){
		(uintptr_t)image, 2, 2, HQ4_FILTER_NEAREST
	};
	if (ioctl(fd, HQ4IO_LISTS, &p)) {
		if (errno != EOPNOTSUPP)
			err(1, "mapped list");
		puts("HQ4_LIST_PASS 0");
	} else {
		if (!p.compiled || !p.lit.generation)
			errx(1, "missing list or texture generation");
		SHOW(blue);
		p.lit.generation = 0;
		memset(image, 0, sizeof(image));
		SHOW(0);
#ifdef HQ4_STRIP_VERSION
		if (caps & HQ4_CAP_STRIPS) {
			/* Reuse the valid mapped triples but address by vertex. */
			struct hq4_strip_scene s = { .lists = p, .alpha = { ONE } };
			s.lists.lit.scene.frame.version = HQ4_STRIP_VERSION;
#define STRIP_BAD() do { \
	if (ioctl(fd, HQ4IO_STRIPS, &s) != -1 || errno != EINVAL) \
		errx(1, "bad strip at line %d, errno %d", __LINE__, errno); \
} while (0)
			r->flags |= HQ4_LIST_TWO_SIDE; STRIP_BAD();
			r->flags = HQ4_LIST_CCW | HQ4_STRIP_BLEND | HQ4_STRIP_KEEP_Z;
			r->first = 1; STRIP_BAD(); r->first = 0;
			r->count = UINT32_MAX; STRIP_BAD(); r->count = 1;
			r->texture = 0; STRIP_BAD(); r->texture = 1;
			s.alpha[0] = 0x7fc00000; STRIP_BAD(); s.alpha[0] = ONE;
			s.lists.triangles = 1; STRIP_BAD(); s.lists.triangles = 0;
			if (ioctl(fd, HQ4IO_STRIPS, &s))
				err(1, "mapped vertex bank replay");
			if (s.lists.compiled != p.compiled)
				errx(1, "mapped vertex bank generation changed");
#undef STRIP_BAD
		}
#endif
		puts("HQ4_LIST_PASS 1");
	}
#undef BAD
#undef SHOW
}
#endif

int
main(int argc, char **argv)
{
	struct hq4_frame f = {
		.vertices = (uintptr_t)scene, .version = HQ4_FRAME_VERSION,
		.triangles = 2, .x = 117, .y = 203, .width = 413, .height = 239,
		.clear = { 0, ONE, 0 }, .depth = HQ4_DEPTH_LEQUAL,
	};
	const uint64_t address = f.vertices;
	int fd = open("/dev/ttyE0", O_RDWR | O_NOCTTY);
	int mode = WSDISPLAYIO_MODE_DUMBFB;
	if (fd < 0)
		err(1, "open");
	setbuf(stdout, NULL);
	REJECT(EBUSY);
	if (ioctl(fd, WSDISPLAYIO_SMODE, &mode))
		err(1, "DUMBFB");
	/* A client inheriting a writable fd from the server cannot present. */
	pid_t child = fork();
	if (child == -1)
		err(1, "fork");
	if (child == 0) {
		struct hq4_material_frame p = { .frame = f };
		p.frame.version = HQ4_MATERIAL_VERSION;
		if (setuid(1234))
			err(1, "setuid");
		REJECT(EPERM);
		if (ioctl(fd, HQ4IO_MATERIALS, &p) != -1 || errno != EPERM)
			errx(1, "unprivileged material submission");
		struct hq4_scene q = { .frame = f };
		q.frame.version = HQ4_SCENE_VERSION;
		if (ioctl(fd, HQ4IO_SCENE, &q) != -1 || errno != EPERM)
			errx(1, "unprivileged scene submission");
		struct hq4_lit_scene lit = { .scene.frame = f };
		lit.scene.frame.version = HQ4_LIT_VERSION;
		if (ioctl(fd, HQ4IO_LIT, &lit) != -1 || errno != EPERM)
			errx(1, "unprivileged lighting submission");
#ifdef HQ4_LIST_VERSION
#ifdef HQ4_STRIP_VERSION
		struct hq4_strip_scene strip = { 0 };
		if (ioctl(fd, HQ4IO_STRIPS, &strip) != -1 || errno != EPERM)
			errx(1, "unprivileged strip submission");
#endif
		struct hq4_list_scene record = { 0 };
		if (ioctl(fd, HQ4IO_LISTS, &record) != -1 || errno != EPERM)
			errx(1, "unprivileged list submission");
#endif
		struct wsdisplay_curpos pos = { 0, 0 };
		if (ioctl(fd, WSDISPLAYIO_SCURPOS, &pos) != -1 || errno != EPERM)
			errx(1, "unprivileged cursor movement");
		_exit(0);
	}
	int status;
	if (waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
	    WEXITSTATUS(status) != 0)
		errx(1, "unprivileged ioctl rejection failed");
	check_cursor(fd);
	uint32_t *fb = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (fb == MAP_FAILED)
		err(1, "mmap");
	if (argc == 2 && !strcmp(argv[1], "lists")) {
#ifdef HQ4_LIST_VERSION
		lists(fd, fb, f);
#else
		puts("HQ4_LIST_SKIP");
#endif
		mode = WSDISPLAYIO_MODE_EMUL;
		if (munmap(fb, SIZE) || ioctl(fd, WSDISPLAYIO_SMODE, &mode))
			err(1, "list restore");
		close(fd);
		return 0;
	}
	f.version++; REJECT(EINVAL); f.version--;
	f.width = UINT32_MAX; REJECT(EINVAL); f.width = 413;
	f.y = HEIGHT; REJECT(EINVAL); f.y = 203;
	f.triangles = HQ4_MAX_TRIANGLES + 1; REJECT(EINVAL); f.triangles = 2;
	f.vertices = 0; REJECT(EFAULT); f.vertices = address;
	scene[5].xyz[0] = 0x7fc00000; REJECT(EINVAL); scene[5].xyz[0] = 0;
	scene[5].rgb[1] = ONE+1; REJECT(EINVAL); scene[5].rgb[1] = 0;
	for (unsigned i = 0; i < SIZE/4; i++)
		fb[i] = 0x21354b;
	usleep(500000);
	puts("HQ4_REJECT_PASS");
	lighting(fd, fb, &f);
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "first swap");
	capture(fb, &f, 0);
	f.version |= HQ4_FRAME_DEFER;
	fb[0] = 0xf1ad48;
	usleep(350000);
	scene[0].rgb[1] = scene[1].rgb[1] = scene[2].rgb[1] = ONE;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "second swap");
	capture(fb, &f, 1);
	f.x = WIDTH - f.width;
	f.y = HEIGHT - f.height;
	f.depth = HQ4_DEPTH_LESS;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "move");
	capture(fb, &f, 2);
	f.x = f.y = 0;
	f.width = 896;
	f.height = 696;
	if (ioctl(fd, HQ4IO_PRESENT, &f))
		err(1, "resize");
	struct timeval t0, t1;
	gettimeofday(&t0, NULL);
	for (int i = 0; i < 30; i++) {
		scene[0].rgb[1] = scene[1].rgb[1] = scene[2].rgb[1] = i & 1 ? 0 : ONE;
		if (ioctl(fd, HQ4IO_PRESENT, &f))
			err(1, "repeat");
	}
	gettimeofday(&t1, NULL);
	printf("PRESENT_MS %ld\n", (long)((t1.tv_sec - t0.tv_sec) * 1000 +
	    (t1.tv_usec - t0.tv_usec) / 1000));
	capture(fb, &f, 3);
	f.version = HQ4_FRAME_VERSION;
	materials(fd, fb, &f);
	black_window(fd, fb);
	resident_window(fd, fb);
	mode = WSDISPLAYIO_MODE_EMUL;
	if (munmap(fb, SIZE) || ioctl(fd, WSDISPLAYIO_SMODE, &mode))
		err(1, "restore");
	REJECT(EBUSY);
	close(fd);
	puts("HQ4_PRESENT_PASS");
	return 0;
}

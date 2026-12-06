#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "fonts.h"
#include "gfx.h"

#define NKEYS 14 // the DS 12, then ZL / ZR
#define NGRID 12 // keys in the top-screen grid and on the bottom screen
#define NLOG 5
#define RIPPLE_FRAMES 20
#define GLITCH_FRAMES 8
#define BOOT_FRAMES 18
#define EXIT_HOLD_FRAMES 90
#define POP_FRAMES 16
// 3D disparity of the top-screen layers in pixels at full slider
#define DEPTH_BACK -6
#define DEPTH_MID -2
#define DEPTH_FRONT 5
#define DEPTH_POP 5 // extra, right after a press
#define DEPTH_KNOB_REST 2 // stick knob at rest
#define DEPTH_KNOB_FULL 9 // stick knob pushed all the way
#define MAX_COUNT 999999u
#define STICK_MAX 156 // libctru Circle Pad / C-stick full deflection
#define GAUGE_R 26
#define TRAIL 12

#ifdef __3DS__
#define HEADER_TEXT "> keytest.3dsx --count"
#define CPU_TEXT "ARM11 OK"
#else
#define HEADER_TEXT "> keytest.nds --count"
#define CPU_TEXT "ARM9 OK"
#endif

enum { SH_RECT, SH_RECT_SMALL, SH_CIRCLE, SH_DPAD, SH_NONE };
enum { DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT };

typedef struct {
	uint32_t bit;
	const char *tag; // grid / LAST code
	const char *irq; // log name
	const char *label;
	int shape, x, y, w, h; // circles: x,y = centre, w = radius; dpad: h = direction
	                       // SH_NONE (top-screen side panels only): x sets the click pan
} Key;

// Grid order on the top screen; geometry is the bottom screen at native res.
static const Key keys[NKEYS] = {
	{ K_A, "A", "KEY_A", "A", SH_CIRCLE, 228, 100, 13, 0 },
	{ K_B, "B", "KEY_B", "B", SH_CIRCLE, 202, 125, 13, 0 },
	{ K_X, "X", "KEY_X", "X", SH_CIRCLE, 202, 75, 13, 0 },
	{ K_Y, "Y", "KEY_Y", "Y", SH_CIRCLE, 176, 100, 13, 0 },
	{ K_L, "L", "KEY_L", "L", SH_RECT, 8, 7, 70, 20 },
	{ K_R, "R", "KEY_R", "R", SH_RECT, 178, 7, 70, 20 },
	{ K_UP, "UP", "KEY_UP", "", SH_DPAD, 43, 64, 24, DIR_UP },
	{ K_DOWN, "DN", "KEY_DOWN", "", SH_DPAD, 43, 112, 24, DIR_DOWN },
	{ K_LEFT, "LT", "KEY_LEFT", "", SH_DPAD, 19, 88, 24, DIR_LEFT },
	{ K_RIGHT, "RT", "KEY_RIGHT", "", SH_DPAD, 67, 88, 24, DIR_RIGHT },
	{ K_START, "ST", "KEY_START", "START", SH_RECT_SMALL, 132, 158, 44, 17 },
	{ K_SELECT, "SE", "KEY_SELECT", "SELECT", SH_RECT_SMALL, 80, 158, 44, 17 },
	{ K_ZL, "ZL", "KEY_ZL", "ZL", SH_NONE, 0, 0, 0, 0 },
	{ K_ZR, "ZR", "KEY_ZR", "ZR", SH_NONE, 255, 0, 0, 0 },
};
enum { KEY_ZL_INDEX = 12, KEY_ZR_INDEX = 13 };

// Touch-only controls on the bottom screen
static const int clr_box[4] = { 98, 7, 60, 20 };
static const int phos_box[4] = { 220, 176, 32, 14 };
static const int snd_box[4] = { 184, 176, 32, 14 };

static const uint32_t phosphors[] = { 0x6bff8f, 0xffb347, 0x6be4ff, 0xf0f0f0 };
#define NPHOS (int)(sizeof(phosphors) / sizeof(phosphors[0]))

typedef struct {
	char text[32];
	int age; // frames since logged, drives the typing reveal
} LogLine;

typedef struct {
	int x, y;               // raw reading, +y up
	int tx[TRAIL], ty[TRAIL]; // recent knob offsets in pixels, for the afterglow trail
} Stick;

static struct {
	uint32_t counts[NKEYS];
	uint32_t total;
	int last;              // key index, -1 before the first press
	int persist[NKEYS];    // 15 while held, then fades like phosphor
	int ripple[NKEYS];     // frames since press, RIPPLE_FRAMES = idle
	int glitch;            // frames since any press
	int pop;               // frames since any press, for the 3D pop-out
	LogLine log[NLOG];     // newest first
	int nlog;
	uint32_t held;
	int touching, tx, ty;
	int pads;
	Stick stick[2];         // Circle Pad, C-stick
	int trail_at;
	int clr_lit, phos_lit, snd_lit; // touch-button flash
	int phos;
	int muted;
	int click, click_pan, click_pitch; // this frame's click, if any
	int exit_hold;
	int exit;
	uint32_t frame;
} st;

static int in_box(const int b[4], int x, int y) {
	return x >= b[0] && x < b[0] + b[2] && y >= b[1] && y < b[1] + b[3];
}

static void push_log(const char *text) {
	memmove(&st.log[1], &st.log[0], sizeof(LogLine) * (NLOG - 1));
	snprintf(st.log[0].text, sizeof(st.log[0].text), "%s", text);
	st.log[0].age = 0;
	if (st.nlog < NLOG) st.nlog++;
}

static void reset_counts(void) {
	memset(st.counts, 0, sizeof(st.counts));
	st.total = 0;
	st.last = -1;
	st.nlog = 0;
	push_log("counters cleared");
}

void ui_init(void) {
	memset(&st, 0, sizeof(st));
	st.last = -1;
	st.glitch = GLITCH_FRAMES;
	st.pop = POP_FRAMES;
	for (int i = 0; i < NKEYS; i++) st.ripple[i] = RIPPLE_FRAMES;
	push_log("keytest ready");
}

// Stick reading to a knob offset on the gauge, kept inside the panel.
static int stick_px(int v) {
	int p = v * GAUGE_R / STICK_MAX;
	return p > GAUGE_R ? GAUGE_R : p < -GAUGE_R ? -GAUGE_R : p;
}

void ui_update(const UiInput *in) {
	char buf[32];
	st.frame++;
	st.held = in->held;
	st.click = 0;

	for (int i = 0; i < NKEYS; i++) {
		if (in->down & keys[i].bit) {
			if (st.counts[i] < MAX_COUNT) st.counts[i]++;
			if (st.total < MAX_COUNT) st.total++;
			st.last = i;
			st.ripple[i] = 0;
			st.glitch = 0;
			st.pop = 0;
			int cx = keys[i].shape == SH_CIRCLE ? keys[i].x : keys[i].x + keys[i].w / 2;
			st.click = 1;
			st.click_pan = cx * 127 / (SCR_W - 1);
			st.click_pitch = i;
			snprintf(buf, sizeof(buf), "irq: %-10s down #%03lu", keys[i].irq, (unsigned long)st.counts[i]);
			push_log(buf);
		} else if (st.ripple[i] < RIPPLE_FRAMES) {
			st.ripple[i]++;
		}
		if (in->held & keys[i].bit) st.persist[i] = 15;
		else if (st.persist[i] > 0) st.persist[i]--;
	}
	if (st.glitch < GLITCH_FRAMES) st.glitch++;
	if (st.pop < POP_FRAMES) st.pop++;
	for (int i = 0; i < st.nlog; i++) st.log[i].age++;

	st.touching = in->touching;
	st.tx = in->tx;
	st.ty = in->ty;
	if (st.clr_lit) st.clr_lit--;
	if (st.phos_lit) st.phos_lit--;
	if (st.snd_lit) st.snd_lit--;
	if (in->touch_down) {
		int button = 1;
		if (in_box(clr_box, in->tx, in->ty)) {
			reset_counts();
			st.clr_lit = 15;
		} else if (in_box(phos_box, in->tx, in->ty)) {
			st.phos = (st.phos + 1) % NPHOS;
			st.phos_lit = 15;
		} else if (in_box(snd_box, in->tx, in->ty)) {
			st.muted = !st.muted;
			st.snd_lit = 15;
		} else {
			button = 0;
		}
		if (button) {
			st.click = 1;
			st.click_pan = 64;
			st.click_pitch = NKEYS;
		} else {
			snprintf(buf, sizeof(buf), "irq: TOUCH x%03d y%03d", in->tx, in->ty);
			push_log(buf);
		}
	}

	st.pads = in->pads;
	st.trail_at = (st.trail_at + 1) % TRAIL;
	int raw[2][2] = { { in->lx, in->ly }, { in->rx, in->ry } };
	for (int i = 0; i < 2; i++) {
		Stick *k = &st.stick[i];
		k->x = raw[i][0];
		k->y = raw[i][1];
		k->tx[st.trail_at] = stick_px(k->x);
		k->ty[st.trail_at] = -stick_px(k->y);
	}

	if ((in->held & (K_START | K_SELECT)) == (K_START | K_SELECT)) {
		if (++st.exit_hold >= EXIT_HOLD_FRAMES) st.exit = 1;
	} else {
		st.exit_hold = 0;
	}
}

// CRT power-on: the picture opens out from a bright line in the middle.
static void boot_mask(uint8_t *fb) {
	if (st.frame >= BOOT_FRAMES) return;
	int half = (int)(SCR_H / 2 * st.frame / BOOT_FRAMES);
	int top = SCR_H / 2 - half, bottom = SCR_H / 2 + half;
	memset(fb, 0, (size_t)top * SCR_W);
	memset(fb + bottom * SCR_W, 0, (size_t)(SCR_H - bottom) * SCR_W);
	gfx_hline(fb, 0, top, SCR_W, 15, 0);
	gfx_hline(fb, 0, bottom > 0 ? bottom - 1 : 0, SCR_W, 15, 0);
}

static void text_right(uint8_t *fb, const Font *f, int right, int y, const char *s, int v) {
	gfx_text(fb, f, right - gfx_text_width(f, s), y, s, v, TEXT_GLOW, -1);
}

void ui_draw_top(uint8_t *fb) {
	ui_draw_top_layers(fb, UI_LAYER_ALL);
}

void ui_draw_top_layers(uint8_t *fb, int layers) {
	char buf[32];
	gfx_clear(fb, 0);

	if (layers & UI_LAYER_BACK) {
		gfx_text(fb, &font_small, 8, 2, HEADER_TEXT, 10, TEXT_GLOW, -1);
		text_right(fb, &font_small, 248, 2, CPU_TEXT, 10);

		static const int log_v[NLOG] = { 15, 12, 9, 7, 5 };
		for (int i = 0; i < st.nlog; i++)
			gfx_text(fb, &font_small, 8, 166 - i * 10, st.log[i].text, log_v[i], TEXT_GLOW, st.log[i].age * 2);
		gfx_text(fb, &font_small, 8, 178, ">", 15, TEXT_GLOW, -1);
		if ((st.frame / 30) % 2 == 0) gfx_fill(fb, 8 + 2 * 6, 181, 5, 8, 15);
	}

	if (layers & UI_LAYER_FRONT) {
		// total and last key jolt sideways for a moment on every press
		int dx = 0, v = 15;
		if (st.glitch < GLITCH_FRAMES / 2) { dx = -2; v = 9; }
		else if (st.glitch < GLITCH_FRAMES) dx = 1;
		snprintf(buf, sizeof(buf), "%06lu", (unsigned long)st.total);
		gfx_text(fb, &font_big, 6 + dx, 10, buf, v, TEXT_GLOW, -1);
		text_right(fb, &font_small, 248, 23, "LAST", 10);
		text_right(fb, &font_medium, 248 + dx, 30, st.last < 0 ? "--" : keys[st.last].tag, v);
	}

	if (layers & UI_LAYER_MID) {
		for (int i = 0; i < NGRID; i++) {
			int x = 8 + (i % 4) * 60, y = 62 + (i / 4) * 12;
			int p = st.persist[i];
			snprintf(buf, sizeof(buf), "[%s]", keys[i].tag);
			char num[8];
			snprintf(num, sizeof(num), "%03lu", (unsigned long)st.counts[i]);
			if (p > 0) gfx_fill(fb, x, y, 56, 11, p);
			if (i == st.last && p < 8) gfx_rect(fb, x, y, 56, 11, 6, 0);
			int mode = p >= 8 ? TEXT_INVERT : TEXT_GLOW;
			gfx_text(fb, &font_small, x + 3, y - 1, buf, 15, mode, -1);
			gfx_text(fb, &font_small, x + 53 - gfx_text_width(&font_small, num), y - 1, num, 15, mode, -1);
		}

		// live view of everything held right now, for multi-key / ghosting checks
		gfx_text(fb, &font_small, 8, 103, "HELD", 7, TEXT_GLOW, -1);
		int hx = 8 + 5 * 6, any = 0;
		for (int i = 0; i < NKEYS; i++) {
			if (!(st.held & keys[i].bit)) continue;
			gfx_text(fb, &font_small, hx, 103, keys[i].tag, 15, TEXT_GLOW, -1);
			hx += (gfx_text_width(&font_small, keys[i].tag) + 6);
			any = 1;
		}
		if (!any) gfx_text(fb, &font_small, hx, 103, "none", 5, TEXT_GLOW, -1);
		if (st.touching) snprintf(buf, sizeof(buf), "TOUCH %03d,%03d", st.tx, st.ty);
		else snprintf(buf, sizeof(buf), "TOUCH ---,---");
		text_right(fb, &font_small, 248, 103, buf, st.touching ? 15 : 5);
		gfx_hline(fb, 8, 117, 240, 3, 2);
	}

	boot_mask(fb);
}

static void arrow(uint8_t *fb, int cx, int cy, int dir, int v, int cut) {
	for (int r = 0; r < 5; r++) {
		for (int s = -r; s <= r; s++) {
			int x, y;
			switch (dir) {
			case DIR_UP: x = cx + s; y = cy - 2 + r; break;
			case DIR_DOWN: x = cx + s; y = cy + 2 - r; break;
			case DIR_LEFT: x = cx - 2 + r; y = cy + s; break;
			default: x = cx + 2 - r; y = cy + s; break;
			}
			if (cut) fb[y * SCR_W + x] = 0;
			else gfx_pixel(fb, x, y, v);
		}
	}
}

// Label centred on (cx, cy); dark cut-out when the button behind is lit.
static void label(uint8_t *fb, const Font *f, int cx, int cy, const char *s, int lit) {
	int caps_mid = f == &font_small ? 6 : 13;
	gfx_text(fb, f, cx - gfx_text_width(f, s) / 2, cy - caps_mid, s, 15,
		lit >= 8 ? TEXT_INVERT : TEXT_GLOW, -1);
}

static void box_button(uint8_t *fb, int x, int y, int w, int h, const char *s, const Font *f, int lit, int dash) {
	gfx_rect(fb, x - 1, y - 1, w + 2, h + 2, 4, 0); // glow
	if (lit > 0) gfx_fill(fb, x, y, w, h, lit);
	gfx_rect(fb, x, y, w, h, 15, dash);
	label(fb, f, x + w / 2, y + h / 2, s, lit);
}

void ui_draw_bottom(uint8_t *fb) {
	char buf[32];
	gfx_clear(fb, 0);

	if (st.touching) {
		gfx_hline(fb, 0, st.ty, SCR_W, 3, 0);
		gfx_vline(fb, st.tx, 0, SCR_H, 3, 0);
	}

	box_button(fb, clr_box[0], clr_box[1], clr_box[2], clr_box[3], "CLR", &font_small, st.clr_lit, 2);

	const char *status = "-- awaiting input --";
	if (st.exit_hold > 0) {
		status = "exiting...";
		int w = 120 * st.exit_hold / EXIT_HOLD_FRAMES;
		gfx_rect(fb, 67, 48, 122, 6, 8, 0);
		gfx_fill(fb, 68, 49, w, 4, 15);
	} else if (st.touching) {
		snprintf(buf, sizeof(buf), "touch x:%03d y:%03d", st.tx, st.ty);
		status = buf;
	}
	gfx_text(fb, &font_small, (SCR_W - gfx_text_width(&font_small, status)) / 2, 34, status,
		st.exit_hold || st.touching ? 15 : 8, TEXT_GLOW, -1);

	gfx_rect(fb, 49, 94, 12, 12, 8, 1); // d-pad hub

	for (int i = 0; i < NGRID; i++) {
		const Key *k = &keys[i];
		int lit = st.persist[i];
		int rip = st.ripple[i];
		int grow = rip * 9 / RIPPLE_FRAMES;
		int rip_v = 12 * (RIPPLE_FRAMES - rip) / RIPPLE_FRAMES;
		switch (k->shape) {
		case SH_CIRCLE:
			if (rip_v > 0) gfx_circle(fb, k->x, k->y, k->w + 2 + grow, rip_v);
			gfx_circle(fb, k->x, k->y, k->w + 1, 4);
			if (lit > 0) gfx_disc(fb, k->x, k->y, k->w, lit);
			gfx_circle(fb, k->x, k->y, k->w, 15);
			label(fb, &font_medium, k->x + 1, k->y, k->label, lit);
			break;
		case SH_DPAD:
			if (rip_v > 0) gfx_rect(fb, k->x - 2 - grow, k->y - 2 - grow, k->w + 4 + 2 * grow, k->w + 4 + 2 * grow, rip_v, 0);
			box_button(fb, k->x, k->y, k->w, k->w, "", &font_small, lit, 0);
			arrow(fb, k->x + k->w / 2, k->y + k->w / 2, k->h, 15, lit >= 8);
			break;
		default:
			if (rip_v > 0) gfx_rect(fb, k->x - 2 - grow, k->y - 2 - grow, k->w + 4 + 2 * grow, k->h + 4 + 2 * grow, rip_v, 0);
			box_button(fb, k->x, k->y, k->w, k->h, k->label,
				k->shape == SH_RECT ? &font_medium : &font_small, lit, 0);
			break;
		}
	}

	gfx_text(fb, &font_small, 6, 177, "hold ST+SE: exit", 5, TEXT_GLOW, -1);
	box_button(fb, phos_box[0], phos_box[1], phos_box[2], phos_box[3], "PHOS", &font_small, st.phos_lit, 0);
	box_button(fb, snd_box[0], snd_box[1], snd_box[2], snd_box[3], st.muted ? "MUTE" : "SND",
		&font_small, st.snd_lit, st.muted ? 1 : 0);

	if (st.touching) {
		gfx_circle(fb, st.tx, st.ty, 4, 12);
		gfx_pixel(fb, st.tx, st.ty, 15);
	}

	boot_mask(fb);
}

// How far a stick is pushed, 0..~141 % (corners of the square range).
static int stick_pct(const Stick *k) {
	int r2 = k->x * k->x + k->y * k->y, pct = 0;
	while ((pct + 1) * (pct + 1) * STICK_MAX * STICK_MAX <= r2 * 10000) pct++; // integer sqrt
	return pct;
}

// One side panel: shoulder button with its count, then a stick gauge with the
// knob, a fading trail of where it has been, and the raw readings. The knob
// and trail go on their own layers so the 3DS can lift them out in 3D.
static void draw_side(uint8_t *fb, int layers, int ox, int key, const char *name, const Stick *k, int present, int button) {
	char buf[16];
	int cx = ox + SIDE_W / 2, cy = 72;

	if (layers & UI_SIDE_BASE) {
		int dim = button ? 15 : 5;
		int lit = button ? st.persist[key] : 0;
		gfx_rect(fb, ox + 3, 1, 58, 18, button ? 4 : 0, 0);
		if (lit > 0) gfx_fill(fb, ox + 4, 2, 56, 16, lit);
		gfx_rect(fb, ox + 4, 2, 56, 16, dim, button ? 0 : 1);
		int mode = lit >= 8 ? TEXT_INVERT : TEXT_GLOW;
		gfx_text(fb, &font_small, ox + 8, 4, keys[key].tag, dim, mode, -1);
		snprintf(buf, sizeof(buf), "%03lu", (unsigned long)st.counts[key]);
		gfx_text(fb, &font_small, ox + 56 - gfx_text_width(&font_small, buf), 4, buf, dim, mode, -1);

		gfx_text(fb, &font_small, ox + (SIDE_W - gfx_text_width(&font_small, name)) / 2, 25, name, present ? 8 : 4, TEXT_GLOW, -1);

		gfx_circle(fb, cx, cy, GAUGE_R + 1, present ? 3 : 0);
		gfx_circle(fb, cx, cy, GAUGE_R, present ? 9 : 4);
		gfx_hline(fb, cx - GAUGE_R + 3, cy, 2 * GAUGE_R - 5, 3, 1);
		gfx_vline(fb, cx, cy - GAUGE_R + 3, 2 * GAUGE_R - 5, 3, 1);
		if (!present) {
			gfx_text(fb, &font_small, cx - 12, cy - 13, "NEW", 6, TEXT_GLOW, -1);
			gfx_text(fb, &font_small, cx - 12, cy - 3, "3DS", 6, TEXT_GLOW, -1);
			gfx_text(fb, &font_small, cx - 12, 102, "----", 4, TEXT_GLOW, -1);
		} else {
			gfx_circle(fb, cx, cy, 3, 4); // centre / dead zone
			snprintf(buf, sizeof(buf), "X%+04d", k->x);
			gfx_text(fb, &font_small, ox + 17, 102, buf, 12, TEXT_GLOW, -1);
			snprintf(buf, sizeof(buf), "Y%+04d", k->y);
			gfx_text(fb, &font_small, ox + 17, 112, buf, 12, TEXT_GLOW, -1);
			int pct = stick_pct(k);
			snprintf(buf, sizeof(buf), "R%3d%%", pct > 999 ? 999 : pct);
			gfx_text(fb, &font_small, ox + 17, 122, buf, 8, TEXT_GLOW, -1);
		}
	}
	if (!present) return;

	if (layers & UI_SIDE_TRAIL) {
		for (int a = TRAIL - 1; a > 0; a--) { // oldest first, brightening
			int i = (st.trail_at - a + TRAIL) % TRAIL;
			gfx_disc(fb, cx + k->tx[i], cy + k->ty[i], 1, 1 + 7 * (TRAIL - a) / TRAIL);
		}
	}
	if (layers & UI_SIDE_KNOB) {
		int kx = cx + k->tx[st.trail_at], ky = cy + k->ty[st.trail_at];
		gfx_circle(fb, kx, ky, 6, 6);
		gfx_disc(fb, kx, ky, 4, 15);
	}
}

void ui_draw_sides(uint8_t *fb) {
	ui_draw_sides_layers(fb, UI_SIDE_ALL);
}

void ui_draw_sides_layers(uint8_t *fb, int layers) {
	gfx_clear(fb, 0);
	int n3ds = st.pads & UI_PAD_CSTICK; // ZL / ZR come with the C-stick
	draw_side(fb, layers, 0, KEY_ZL_INDEX, "CIRCLE", &st.stick[0], st.pads & UI_PAD_CIRCLE, n3ds);
	draw_side(fb, layers, SIDE_W, KEY_ZR_INDEX, "C-STICK", &st.stick[1], n3ds, n3ds);
	boot_mask(fb);
}

uint32_t ui_phosphor(void) {
	return phosphors[st.phos];
}

int ui_brightness(void) {
	// short dip every four seconds, like the design's flicker keyframes
	uint32_t t = st.frame % 240;
	return (t >= 120 && t < 123) ? 232 : 256;
}

int ui_exit_requested(void) {
	return st.exit;
}

static int div_round(int a, int b) {
	return a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b);
}

// Disparities in 1/256 px at full slider -> whole-pixel shifts per eye.
static void eye_shifts(const int depth[3], int slider, int left[3], int right[3]) {
	for (int i = 0; i < 3; i++) {
		int d = depth[i] * slider / 256;
		left[i] = div_round(d, 512);
		right[i] = left[i] - div_round(d, 256);
	}
}

void ui_stereo_shifts(int slider, int left[3], int right[3]) {
	int depth[3] = { DEPTH_BACK * 256, DEPTH_MID * 256, DEPTH_FRONT * 256 };
	int t = POP_FRAMES - st.pop; // eases back from full pop-out: (1 - t)^2
	depth[2] += DEPTH_POP * 256 * t * t / (POP_FRAMES * POP_FRAMES);
	eye_shifts(depth, slider, left, right);
}

void ui_side_stereo_shifts(int panel, int slider, int left[3], int right[3]) {
	// the knob rises with deflection like a tilting joystick; the trail
	// hangs halfway, the gauge stays at screen depth
	int pct = stick_pct(&st.stick[panel]);
	if (pct > 100) pct = 100;
	int knob = (DEPTH_KNOB_REST + (DEPTH_KNOB_FULL - DEPTH_KNOB_REST) * pct / 100) * 256;
	int depth[3] = { 0, knob / 2, knob };
	eye_shifts(depth, slider, left, right);
}

int ui_click(int *pan, int *pitch) {
	if (!st.click || st.muted) return 0;
	*pan = st.click_pan;
	*pitch = st.click_pitch;
	return 1;
}

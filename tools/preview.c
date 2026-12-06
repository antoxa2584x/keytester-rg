// Host-side preview: runs the UI with scripted input and writes both screens,
// stacked like the console, to a PPM. Build from the repo root:
//   gcc -O2 -Iinclude tools/preview.c source/common/*.c -o build-host/preview -lm
//   build-host/preview out.ppm [frames] [scenario] [3d|sides|sides3d]
// With "3d" the image holds the top screen's left eye above its right eye, at
// full 3D slider; "sides" shows the 3DS side panels flat and "sides3d" their
// left eye above their right eye. Build with
// -D__3DS__ for the 3DS header text, moving sticks and ZL / ZR presses.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "ui.h"

#define GAP 16
#define SCALE 2

static uint8_t top[SCR_W * SCR_H], bottom[SCR_W * SCR_H];
static uint8_t layer[3][SCR_W * SCR_H];
static uint8_t panel[SCR_W * SCR_H];
static uint32_t vram[SCR_W * SCR_H / 4];

static void tap(UiInput *in, int x, int y) {
	in->touching = 1;
	in->touch_down = 1;
	in->tx = x;
	in->ty = y;
}

// scenario 0: a burst of presses, then A + RIGHT held and a stylus touch
// scenario 1: holding START + SELECT towards the exit
// scenario 2: amber phosphor, presses, then UP + B + L + R held together
// scenario 3: cyan phosphor, presses, then X held
static void script(int f, int scenario, UiInput *in) {
	static const uint32_t seq[] = { K_A, K_RIGHT, K_B, K_A, K_UP, K_L, K_X, K_A, K_SELECT, K_Y, K_R, K_DOWN };
	memset(in, 0, sizeof(*in));
	if (scenario == 1) {
		if (f > 30) in->held = K_START | K_SELECT;
		if (f == 31) in->down = in->held;
		return;
	}
	if (scenario == 2 || scenario == 3) {
		if (f == 2 || (scenario == 3 && f == 4)) tap(in, 236, 183); // PHOS
		if (f >= 20 && f < 20 + 12 * 4) {
			int i = (f - 20) / 4;
			if ((f - 20) % 4 < 2) in->held = seq[(i * 5) % 12];
			if ((f - 20) % 4 == 0) in->down = seq[(i * 5) % 12];
		}
		int t = 20 + 12 * 4 + 6;
		uint32_t hold = scenario == 2 ? (K_UP | K_B | K_L | K_R) : K_X;
		if (f >= t) in->held = hold;
		if (f == t) in->down = hold;
		return;
	}
	if (f >= 20 && f < 20 + 12 * 6) {
		int i = (f - 20) / 6;
		if ((f - 20) % 6 < 3) in->held = seq[i];
		if ((f - 20) % 6 == 0) in->down = seq[i];
	}
	int t = 20 + 12 * 6 + 10;
	if (f >= t) in->held = K_A | K_RIGHT;
	if (f == t) in->down = K_A | K_RIGHT;
	if (f >= t + 4) { in->touching = 1; in->tx = 130; in->ty = 140; in->touch_down = f == t + 4; }
}

#ifdef __3DS__
// Circle Pad sweeping round its rim, C-stick nudged up-right, ZL then ZR tapped.
static void sticks(int f, UiInput *in) {
	in->pads = UI_PAD_CIRCLE | UI_PAD_CSTICK;
	in->lx = (int)(150 * cos(f * 0.11));
	in->ly = (int)(150 * sin(f * 0.11));
	in->rx = (int)(70 + 20 * sin(f * 0.05));
	in->ry = 95;
	if (f >= 60 && f < 64) in->held |= K_ZL;
	if (f == 60) in->down |= K_ZL;
	if (f >= 100) in->held |= K_ZR;
	if (f == 100) in->down |= K_ZR;
}
#endif

static void blit(uint8_t *rgb, int oy, const uint8_t *fb, const uint32_t pal[32]) {
	gfx_present(vram, fb); // same scanline pass as the DS
	const uint8_t *px = (const uint8_t *)vram;
	int w = SCR_W * SCALE;
	for (int y = 0; y < SCR_H * SCALE; y++)
		for (int x = 0; x < w; x++) {
			uint32_t c = pal[px[(y / SCALE) * SCR_W + x / SCALE]];
			uint8_t *o = &rgb[((oy + y) * w + x) * 3];
			o[0] = c >> 16; o[1] = c >> 8; o[2] = c;
		}
}

int main(int argc, char **argv) {
	const char *out = argc > 1 ? argv[1] : "preview.ppm";
	int frames = argc > 2 ? atoi(argv[2]) : 120;
	int scenario = argc > 3 ? atoi(argv[3]) : 0;
	int stereo = argc > 4 && strcmp(argv[4], "3d") == 0;
	int sides = argc > 4 && strcmp(argv[4], "sides") == 0;
	int sides3d = argc > 4 && strcmp(argv[4], "sides3d") == 0;

	ui_init();
	UiInput in;
	for (int f = 0; f < frames; f++) {
		script(f, scenario, &in);
#ifdef __3DS__
		sticks(f, &in);
#endif
		ui_update(&in);
	}
	if (stereo) {
		static const int bits[3] = { UI_LAYER_BACK, UI_LAYER_MID, UI_LAYER_FRONT };
		for (int i = 0; i < 3; i++) ui_draw_top_layers(layer[i], bits[i]);
		const uint8_t *const layers[3] = { layer[0], layer[1], layer[2] };
		int shift_l[3], shift_r[3];
		ui_stereo_shifts(256, shift_l, shift_r);
		gfx_compose(top, layers, shift_l, 3);
		gfx_compose(bottom, layers, shift_r, 3);
	} else if (sides3d) {
		static const int bits[3] = { UI_SIDE_BASE, UI_SIDE_TRAIL, UI_SIDE_KNOB };
		for (int i = 0; i < 3; i++) ui_draw_sides_layers(layer[i], bits[i]);
		const uint8_t *const layers[3] = { layer[0], layer[1], layer[2] };
		memset(top, 0, sizeof(top));
		memset(bottom, 0, sizeof(bottom));
		for (int p = 0; p < 2; p++) { // each panel at its own depth, as on the 3DS
			int shift[2][3];
			ui_side_stereo_shifts(p, 256, shift[0], shift[1]);
			for (int e = 0; e < 2; e++) {
				gfx_compose(panel, layers, shift[e], 3);
				uint8_t *dst = e ? bottom : top;
				for (int y = 0; y < SCR_H; y++)
					memcpy(dst + y * SCR_W + p * SIDE_W, panel + y * SCR_W + p * SIDE_W, SIDE_W);
			}
		}
	} else if (sides) {
		ui_draw_sides(top);
		ui_draw_bottom(bottom);
	} else {
		ui_draw_top(top);
		ui_draw_bottom(bottom);
	}

	uint32_t pal[32];
	gfx_palette(pal, ui_phosphor(), ui_brightness());
	int w = SCR_W * SCALE, h = SCR_H * SCALE * 2 + GAP;
	uint8_t *rgb = calloc((size_t)w * h, 3);
	blit(rgb, 0, top, pal);
	blit(rgb, SCR_H * SCALE + GAP, bottom, pal);

	FILE *fp = fopen(out, "wb");
	if (!fp) return 1;
	fprintf(fp, "P6\n%d %d\n255\n", w, h);
	fwrite(rgb, 3, (size_t)w * h, fp);
	fclose(fp);
	return 0;
}

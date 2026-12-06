// 3DS / New 3DS entry point. The shared 256x192 UI is shown 1:1 in the middle
// of each screen (no blurry scaling), framed by a dim bezel; the top screen's
// margins show ZL + Circle Pad on the left and ZR + C-stick on the right,
// where they sit on the console. The top screen is
// stereoscopic: its depth layers are composited per eye with a parallax that
// follows the 3D slider, so the log sinks into the screen and the counter
// pops out, jumping further forward on every press.
#include <3ds.h>
#include <math.h> // fminf
#include <string.h>

#include "click.h"
#include "gfx.h"
#include "ui.h"

#define TOP_W 400
#define BOT_W 320
#define LCD_H 240
#define TOP_OX ((TOP_W - SCR_W) / 2)
#define BOT_OX ((BOT_W - SCR_W) / 2)
#define OY ((LCD_H - SCR_H) / 2)
#define SIDE_L_X (TOP_OX - 6 - SIDE_W)     // side panels, clear of the bezel
#define SIDE_R_X (TOP_OX + SCR_W + 6)

#define KEYS (0xfff | KEY_ZL | KEY_ZR) // A..Y share the DS bit layout
#define VOICES 4
#define CLICK_VOLUME 0.7f

static uint8_t layer[3][SCR_W * SCR_H];
static uint8_t eye[2][SCR_W * SCR_H];
static uint8_t bottom[SCR_W * SCR_H];
static uint8_t sides[SCR_W * SCR_H];
static u16 pal[32];

static int8_t *click_pcm;
static ndspWaveBuf wave[VOICES];
static int sound_ok, next_voice;

static void sound_init(void) {
	// ndsp needs the DSP firmware dump (sdmc:/3ds/dspfirm.cdc); run silent without it
	if (R_FAILED(ndspInit())) return;
	click_pcm = linearAlloc(CLICK_LEN);
	if (!click_pcm) {
		ndspExit();
		return;
	}
	click_generate(click_pcm);
	DSP_FlushDataCache(click_pcm, CLICK_LEN);
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	for (int ch = 0; ch < VOICES; ch++) {
		ndspChnReset(ch);
		ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
		ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM8);
	}
	sound_ok = 1;
}

static void sound_exit(void) {
	if (!sound_ok) return;
	ndspExit();
	linearFree(click_pcm);
}

static void play_click(void) {
	int pan, pitch;
	if (!ui_click(&pan, &pitch) || !sound_ok) return;
	int ch = next_voice;
	next_voice = (next_voice + 1) % VOICES;
	float p = pan / 127.0f, mix[12] = { 0 };
	mix[0] = CLICK_VOLUME * fminf(1.0f, 2.0f * (1.0f - p));
	mix[1] = CLICK_VOLUME * fminf(1.0f, 2.0f * p);
	ndspChnWaveBufClear(ch);
	ndspChnSetMix(ch, mix);
	ndspChnSetRate(ch, click_rate(pitch));
	memset(&wave[ch], 0, sizeof(wave[ch]));
	wave[ch].data_vaddr = click_pcm;
	wave[ch].nsamples = CLICK_LEN;
	ndspChnWaveBufAdd(ch, &wave[ch]);
}

static void load_palette(void) {
	uint32_t rgb[32];
	gfx_palette(rgb, ui_phosphor(), ui_brightness());
	for (int i = 0; i < 32; i++)
		pal[i] = ((rgb[i] >> 19) & 31) << 11 | ((rgb[i] >> 10) & 63) << 5 | ((rgb[i] >> 3) & 31);
}

// 3DS framebuffers are rotated: each screen column is LCD_H pixels, bottom to top.
static inline void put(u16 *fb, int x, int y, u16 c) {
	fb[x * LCD_H + (LCD_H - 1 - y)] = c;
}

// Clears a screen and draws the bezel around the centred 256x192 picture.
static void draw_bezel(u16 *fb, int scr_w, int ox) {
	for (int i = 0; i < scr_w * LCD_H; i++) fb[i] = pal[0];
	int x0 = ox - 4, y0 = OY - 4, x1 = ox + SCR_W + 3, y1 = OY + SCR_H + 3;
	for (int x = x0 + 2; x <= x1 - 2; x++) {
		put(fb, x, y0, pal[4]);
		put(fb, x, y1, pal[4]);
	}
	for (int y = y0 + 2; y <= y1 - 2; y++) {
		put(fb, x0, y, pal[4]);
		put(fb, x1, y, pal[4]);
	}
	put(fb, x0 + 1, y0 + 1, pal[4]);
	put(fb, x1 - 1, y0 + 1, pal[4]);
	put(fb, x0 + 1, y1 - 1, pal[4]);
	put(fb, x1 - 1, y1 - 1, pal[4]);
}

// Writes columns sx0..sx0+w-1 of a 256x192 intensity frame at (ox, OY),
// dimming odd lines for scanlines.
static void blit(u16 *fb, const uint8_t *src, int sx0, int w, int ox) {
	for (int sx = sx0; sx < sx0 + w; sx++) {
		u16 *col = fb + (ox + sx - sx0) * LCD_H + (LCD_H - 1 - OY);
		for (int sy = 0; sy < SCR_H; sy++)
			col[-sy] = pal[src[sy * SCR_W + sx] | ((sy & 1) << 4)];
	}
}

static void draw_screen(gfxScreen_t screen, gfx3dSide_t side, int scr_w, int ox, const uint8_t *src) {
	u16 *fb = (u16 *)gfxGetFramebuffer(screen, side, NULL, NULL);
	draw_bezel(fb, scr_w, ox);
	blit(fb, src, 0, SCR_W, ox);
	if (screen == GFX_TOP) { // side panels sit at screen depth in both eyes
		blit(fb, sides, 0, SIDE_W, SIDE_L_X);
		blit(fb, sides, SIDE_W, SIDE_W, SIDE_R_X);
	}
}

static void draw_top(void) {
	static const int layer_bits[3] = { UI_LAYER_BACK, UI_LAYER_MID, UI_LAYER_FRONT };
	for (int i = 0; i < 3; i++) ui_draw_top_layers(layer[i], layer_bits[i]);
	ui_draw_sides(sides);

	int slider = (int)(osGet3DSliderState() * 256.0f);
	int shift_l[3], shift_r[3];
	ui_stereo_shifts(slider, shift_l, shift_r);

	const uint8_t *const layers[3] = { layer[0], layer[1], layer[2] };
	gfx_compose(eye[0], layers, shift_l, 3);
	draw_screen(GFX_TOP, GFX_LEFT, TOP_W, TOP_OX, eye[0]);
	if (slider > 0) {
		gfx_compose(eye[1], layers, shift_r, 3);
		draw_screen(GFX_TOP, GFX_RIGHT, TOP_W, TOP_OX, eye[1]);
	} else {
		draw_screen(GFX_TOP, GFX_RIGHT, TOP_W, TOP_OX, eye[0]);
	}
}

static int clamp(int v, int lo, int hi) {
	return v < lo ? lo : v > hi ? hi : v;
}

int main(int argc, char *argv[]) {
	osSetSpeedupEnable(true); // 804MHz on New 3DS, ignored on the original
	gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
	gfxSet3D(true);
	bool n3ds = false;
	APT_CheckNew3DS(&n3ds);
	// C-stick and ZL / ZR come from ir:rst; hidScanInput merges them once it runs
	if (n3ds && R_FAILED(irrstInit())) n3ds = false;
	sound_init();
	ui_init();

	while (aptMainLoop()) {
		hidScanInput();
		u32 held = hidKeysHeld(), down = hidKeysDown();
		UiInput in = { 0 };
		in.held = held & KEYS;
		in.down = down & KEYS;
		circlePosition pos;
		hidCircleRead(&pos);
		in.pads = UI_PAD_CIRCLE;
		in.lx = pos.dx;
		in.ly = pos.dy;
		if (n3ds) {
			hidCstickRead(&pos);
			in.pads |= UI_PAD_CSTICK;
			in.rx = pos.dx;
			in.ry = pos.dy;
		}
		if (held & KEY_TOUCH) {
			touchPosition tp;
			hidTouchRead(&tp);
			in.touching = 1;
			in.touch_down = (down & KEY_TOUCH) != 0;
			in.tx = clamp(tp.px - BOT_OX, 0, SCR_W - 1);
			in.ty = clamp(tp.py - OY, 0, SCR_H - 1);
		}
		ui_update(&in);
		if (ui_exit_requested()) break;
		play_click();

		load_palette();
		draw_top();
		ui_draw_bottom(bottom);
		draw_screen(GFX_BOTTOM, GFX_LEFT, BOT_W, BOT_OX, bottom);

		gfxFlushBuffers();
		gfxSwapBuffers();
		gspWaitForVBlank();
	}

	sound_exit();
	if (n3ds) irrstExit();
	gfxExit();
	return 0;
}

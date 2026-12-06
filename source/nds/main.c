// DS entry point: both screens run as 8bpp bitmaps, double-buffered in VRAM.
// Frames are drawn in main RAM and copied to the hidden page, which is shown
// at the next vblank, so the picture never tears.
#include <nds.h>

#include "click.h"
#include "gfx.h"
#include "ui.h"

#define PAGE_BASE(page) ((page) * 4) // 64KB bitmap = 4 x 16KB map-base units

#define CLICK_VOLUME 90

static uint8_t fb_top[SCR_W * SCR_H] __attribute__((aligned(4)));
static uint8_t fb_bottom[SCR_W * SCR_H] __attribute__((aligned(4)));
static int8_t click_pcm[CLICK_LEN] __attribute__((aligned(32)));

static void make_click(void) {
	click_generate(click_pcm);
	DC_FlushRange(click_pcm, sizeof(click_pcm)); // the ARM7 reads it from RAM
}

static void play_click(void) {
	int pan, pitch;
	if (!ui_click(&pan, &pitch)) return;
	// each key ticks at a slightly different pitch, panned to where it sits
	soundPlaySample(click_pcm, SoundFormat_8Bit, sizeof(click_pcm),
		click_rate(pitch), CLICK_VOLUME, pan, false, 0);
}

static void set_page(int page) {
	REG_BG3CNT = (REG_BG3CNT & ~(31 << 8)) | (PAGE_BASE(page) << 8);
	REG_BG3CNT_SUB = (REG_BG3CNT_SUB & ~(31 << 8)) | (PAGE_BASE(page) << 8);
}

static void load_palette(void) {
	uint32_t rgb[32];
	gfx_palette(rgb, ui_phosphor(), ui_brightness());
	for (int i = 0; i < 32; i++) {
		u16 c = RGB15((rgb[i] >> 19) & 31, (rgb[i] >> 11) & 31, (rgb[i] >> 3) & 31);
		BG_PALETTE[i] = c;
		BG_PALETTE_SUB[i] = c;
	}
}

int main(int argc, char *argv[]) {
	videoSetMode(MODE_5_2D);
	videoSetModeSub(MODE_5_2D);
	vramSetBankA(VRAM_A_MAIN_BG);
	vramSetBankC(VRAM_C_SUB_BG);
	bgInit(3, BgType_Bmp8, BgSize_B8_256x256, PAGE_BASE(0), 0);
	bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, PAGE_BASE(0), 0);
	bgUpdate(); // commit the identity affine matrices for both bitmaps
	lcdMainOnTop();

	soundEnable();
	make_click();

	ui_init();
	int shown = 0;

	while (pmMainLoop()) {
		scanKeys();
		TouchData touch;
		UiInput in = { 0 };
		in.held = keysHeld();
		in.down = keysDown();
		in.touching = (in.held & KEY_TOUCH) && touchRead(&touch);
		if (in.touching) {
			in.tx = touch.px;
			in.ty = touch.py;
			in.touch_down = (in.down & KEY_TOUCH) != 0;
		}
		ui_update(&in);
		if (ui_exit_requested()) break;
		play_click();

		ui_draw_top(fb_top);
		ui_draw_bottom(fb_bottom);
		int back = shown ^ 1;
		gfx_present((volatile uint32_t *)BG_BMP_RAM(PAGE_BASE(back)), fb_top);
		gfx_present((volatile uint32_t *)BG_BMP_RAM_SUB(PAGE_BASE(back)), fb_bottom);

		swiWaitForVBlank();
		set_page(back);
		load_palette();
		shown = back;
	}

	return 0;
}

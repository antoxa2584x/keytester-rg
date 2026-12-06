// Key tester state and screens. Platform independent: main.c feeds it DS
// input, tools/preview.c feeds it scripted input on a PC.
#ifndef UI_H
#define UI_H

#include <stdint.h>

// Same bit layout as libnds KEY_* so keysHeld() can be passed straight in.
enum {
	K_A = 1 << 0, K_B = 1 << 1, K_SELECT = 1 << 2, K_START = 1 << 3,
	K_RIGHT = 1 << 4, K_LEFT = 1 << 5, K_UP = 1 << 6, K_DOWN = 1 << 7,
	K_R = 1 << 8, K_L = 1 << 9, K_X = 1 << 10, K_Y = 1 << 11,
	K_ZL = 1 << 14, K_ZR = 1 << 15, // New 3DS, same bits as libctru
};

// Analog controls present on this console (UiInput.pads)
enum {
	UI_PAD_CIRCLE = 1 << 0, // 3DS Circle Pad
	UI_PAD_CSTICK = 1 << 1, // New 3DS C-stick (also means ZL / ZR exist)
};

typedef struct {
	uint32_t held, down; // key bitmasks
	int touching, touch_down; // stylus on screen / landed this frame
	int tx, ty;
	int pads;     // UI_PAD_* flags; 0 on DS
	int lx, ly;   // Circle Pad, about -156..156, +y up
	int rx, ry;   // C-stick, same range
} UiInput;

#define SIDE_W 64 // width of each 3DS side panel

// Top-screen depth layers for stereoscopic 3D, back to front.
enum {
	UI_LAYER_BACK = 1 << 0,  // header and log, deepest into the screen
	UI_LAYER_MID = 1 << 1,   // key grid and held keys
	UI_LAYER_FRONT = 1 << 2, // total and last key, popping out
	UI_LAYER_ALL = 7,
};

void ui_init(void);
void ui_update(const UiInput *in);
void ui_draw_top(uint8_t *fb); // all layers
void ui_draw_top_layers(uint8_t *fb, int layers);
void ui_draw_bottom(uint8_t *fb);
// 3DS side panels for the top screen's margins: ZL + Circle Pad drawn in
// x 0..SIDE_W-1 of fb, ZR + C-stick in x SIDE_W..2*SIDE_W-1.
enum {
	UI_SIDE_BASE = 1 << 0,  // shoulder button, gauge ring, readings
	UI_SIDE_TRAIL = 1 << 1, // afterglow trail of the knob
	UI_SIDE_KNOB = 1 << 2,  // the knob itself
	UI_SIDE_ALL = 7,
};
void ui_draw_sides(uint8_t *fb); // all layers
void ui_draw_sides_layers(uint8_t *fb, int layers);
// Per-eye shifts of the BASE, TRAIL and KNOB layers of panel 0 (Circle Pad)
// or 1 (C-stick): the knob rises out of the screen the further it is pushed.
void ui_side_stereo_shifts(int panel, int slider, int left[3], int right[3]);

// Per-eye horizontal shifts of the BACK, MID and FRONT layers for a 3D slider
// position of 0..256. Positive disparity pops out of the screen, and the
// front layer jumps further out right after a press.
void ui_stereo_shifts(int slider, int left[3], int right[3]);

uint32_t ui_phosphor(void); // RGB888 of the current phosphor colour
int ui_brightness(void);    // 0..256, dips briefly for CRT flicker
int ui_exit_requested(void);

// Whether this frame should click. pan is 0 (left) .. 127 (right), from the
// button's place on the console; pitch is 0..NKEYS, higher for touch controls.
int ui_click(int *pan, int *pitch);

#endif

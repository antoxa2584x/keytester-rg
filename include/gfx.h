// Software renderer for 256x192 8bpp framebuffers holding phosphor
// intensities 0..15. Drawing uses max-blending, so overlapping glows add up
// the way light does instead of covering each other.
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define SCR_W 256
#define SCR_H 192
#define LEVELS 16

typedef struct {
	uint8_t cw, ch;    // glyph cell size including glow padding
	uint8_t adv, pad;  // pen advance, glow padding on each side
	const uint8_t *map;  // ASCII 32..127 -> glyph index, 255 = missing
	const uint8_t *data; // cw*ch intensities per glyph
} Font;

enum { TEXT_GLOW, TEXT_INVERT };

void gfx_clear(uint8_t *fb, uint8_t v);
void gfx_pixel(uint8_t *fb, int x, int y, int v);
void gfx_fill(uint8_t *fb, int x, int y, int w, int h, int v);
void gfx_hline(uint8_t *fb, int x, int y, int w, int v, int dash);
void gfx_vline(uint8_t *fb, int x, int y, int h, int v, int dash);
void gfx_rect(uint8_t *fb, int x, int y, int w, int h, int v, int dash);
void gfx_circle(uint8_t *fb, int cx, int cy, int r, int v);
void gfx_disc(uint8_t *fb, int cx, int cy, int r, int v);

// Draws up to max_chars of s with its cell's top-left at (x, y). TEXT_INVERT
// cuts dark text out of an already lit area.
void gfx_text(uint8_t *fb, const Font *f, int x, int y, const char *s, int v, int mode, int max_chars);
int gfx_text_width(const Font *f, const char *s);

// 32 RGB888 entries: 0..15 lit levels, 16..31 the same levels dimmed for
// scanlines. brightness is 0..256.
void gfx_palette(uint32_t out[32], uint32_t phosphor, int brightness);

// Merges n layers into out, each moved shift[i] pixels to the right
// (max-blended, so light adds up). One eye of a stereoscopic frame.
void gfx_compose(uint8_t *out, const uint8_t *const layers[], const int shift[], int n);

// Copies a frame into 32-bit-wide destination memory, dimming odd lines.
void gfx_present(volatile uint32_t *dst, const uint8_t *fb);

#endif

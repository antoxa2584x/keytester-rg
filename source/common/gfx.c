#include "gfx.h"

#include <string.h>

#define BG_RGB 0x070b08

static inline void plot(uint8_t *fb, int x, int y, int v) {
	if ((unsigned)x >= SCR_W || (unsigned)y >= SCR_H) return;
	uint8_t *p = &fb[y * SCR_W + x];
	if (v > *p) *p = (uint8_t)v;
}

void gfx_clear(uint8_t *fb, uint8_t v) {
	memset(fb, v, SCR_W * SCR_H);
}

void gfx_pixel(uint8_t *fb, int x, int y, int v) {
	plot(fb, x, y, v);
}

void gfx_fill(uint8_t *fb, int x, int y, int w, int h, int v) {
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > SCR_W) w = SCR_W - x;
	if (y + h > SCR_H) h = SCR_H - y;
	if (w <= 0 || h <= 0) return;
	for (int j = 0; j < h; j++) {
		uint8_t *p = &fb[(y + j) * SCR_W + x];
		for (int i = 0; i < w; i++)
			if (v > p[i]) p[i] = (uint8_t)v;
	}
}

// dash > 0 draws dash-pixel segments separated by dash-pixel gaps
void gfx_hline(uint8_t *fb, int x, int y, int w, int v, int dash) {
	for (int i = 0; i < w; i++)
		if (!dash || (i / dash) % 2 == 0) plot(fb, x + i, y, v);
}

void gfx_vline(uint8_t *fb, int x, int y, int h, int v, int dash) {
	for (int i = 0; i < h; i++)
		if (!dash || (i / dash) % 2 == 0) plot(fb, x, y + i, v);
}

void gfx_rect(uint8_t *fb, int x, int y, int w, int h, int v, int dash) {
	gfx_hline(fb, x, y, w, v, dash);
	gfx_hline(fb, x, y + h - 1, w, v, dash);
	gfx_vline(fb, x, y + 1, h - 2, v, dash);
	gfx_vline(fb, x + w - 1, y + 1, h - 2, v, dash);
}

void gfx_circle(uint8_t *fb, int cx, int cy, int r, int v) {
	int x = r, y = 0, err = 1 - r;
	while (x >= y) {
		plot(fb, cx + x, cy + y, v); plot(fb, cx - x, cy + y, v);
		plot(fb, cx + x, cy - y, v); plot(fb, cx - x, cy - y, v);
		plot(fb, cx + y, cy + x, v); plot(fb, cx - y, cy + x, v);
		plot(fb, cx + y, cy - x, v); plot(fb, cx - y, cy - x, v);
		y++;
		if (err < 0) {
			err += 2 * y + 1;
		} else {
			x--;
			err += 2 * (y - x) + 1;
		}
	}
}

void gfx_disc(uint8_t *fb, int cx, int cy, int r, int v) {
	for (int y = -r; y <= r; y++)
		for (int x = -r; x <= r; x++)
			if (x * x + y * y <= r * r + r) plot(fb, cx + x, cy + y, v);
}

void gfx_text(uint8_t *fb, const Font *f, int x, int y, const char *s, int v, int mode, int max_chars) {
	int gsize = f->cw * f->ch;
	for (int n = 0; *s && n != max_chars; s++, n++, x += f->adv) {
		unsigned c = (unsigned char)*s;
		if (c < 32 || c > 127 || f->map[c - 32] == 255) continue;
		const uint8_t *g = f->data + f->map[c - 32] * gsize;
		int gx = x - f->pad, gy = y - f->pad;
		for (int j = 0; j < f->ch; j++) {
			int py = gy + j;
			if ((unsigned)py >= SCR_H) continue;
			for (int i = 0; i < f->cw; i++) {
				int a = g[j * f->cw + i];
				int px = gx + i;
				if (!a || (unsigned)px >= SCR_W) continue;
				uint8_t *p = &fb[py * SCR_W + px];
				if (mode == TEXT_INVERT) {
					// cut hard so thin strokes stay readable, but leave the
					// faint halo alone; a cut-out halo would smear the glyph
					if (a < 4) continue;
					int cut = LEVELS - 1 - 2 * a;
					if (cut < 0) cut = 0;
					if (cut < *p) *p = (uint8_t)cut;
				} else {
					int lit = (a * v + 7) / 15;
					if (lit > *p) *p = (uint8_t)lit;
				}
			}
		}
	}
}

int gfx_text_width(const Font *f, const char *s) {
	return (int)strlen(s) * f->adv;
}

void gfx_palette(uint32_t out[32], uint32_t phosphor, int brightness) {
	for (int i = 0; i < 32; i++) {
		int level = i & 15;
		int k = level * brightness / 15; // 0..256
		if (i >= 16) k = k * 5 / 8;      // scanline gap
		uint32_t rgb = 0;
		for (int sh = 0; sh <= 16; sh += 8) {
			int bg = (BG_RGB >> sh) & 255, fg = (phosphor >> sh) & 255;
			int c = bg + (fg - bg) * k / 256;
			rgb |= (uint32_t)(c < 0 ? 0 : c > 255 ? 255 : c) << sh;
		}
		out[i] = rgb;
	}
}

void gfx_compose(uint8_t *out, const uint8_t *const layers[], const int shift[], int n) {
	memset(out, 0, SCR_W * SCR_H);
	for (int l = 0; l < n; l++) {
		int s = shift[l];
		int x0 = s > 0 ? s : 0, x1 = s < 0 ? SCR_W + s : SCR_W;
		for (int y = 0; y < SCR_H; y++) {
			const uint8_t *src = layers[l] + y * SCR_W - s;
			uint8_t *dst = out + y * SCR_W;
			for (int x = x0; x < x1; x++)
				if (src[x] > dst[x]) dst[x] = src[x];
		}
	}
}

void gfx_present(volatile uint32_t *dst, const uint8_t *fb) {
	const uint32_t *src = (const uint32_t *)fb;
	for (int y = 0; y < SCR_H; y++) {
		uint32_t or_mask = (y & 1) ? 0x10101010u : 0;
		for (int i = 0; i < SCR_W / 4; i++)
			*dst++ = *src++ | or_mask;
	}
}

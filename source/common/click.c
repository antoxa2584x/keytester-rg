#include "click.h"

void click_generate(int8_t out[CLICK_LEN]) {
	uint32_t seed = 0x1234567;
	int env = 127 << 8;
	for (int i = 0; i < CLICK_LEN; i++) {
		seed = seed * 1664525u + 1013904223u;
		int noise = (int)(seed >> 24) - 128;
		int square = ((i * 2000 / CLICK_RATE) & 1) ? 64 : -64;
		int s = ((noise + square) / 2) * (env >> 8) / 127;
		out[i] = (int8_t)(s > 127 ? 127 : s < -128 ? -128 : s);
		env -= env / 90; // ~2.7ms time constant
	}
}

// The key click, synthesised at startup so no audio asset is needed.
#ifndef CLICK_H
#define CLICK_H

#include <stdint.h>

#define CLICK_RATE 32768 // base sample rate; each key plays it a little faster
#define CLICK_LEN 640    // ~20ms

// Mechanical tick: a burst of noise over a 2kHz square, decaying fast.
void click_generate(int8_t out[CLICK_LEN]);

// Playback rate for a ui_click() pitch.
static inline int click_rate(int pitch) {
	return CLICK_RATE + pitch * 1200;
}

#endif

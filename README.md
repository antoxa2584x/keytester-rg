<div align="center">

<img src="docs/icon.png" width="96" alt="Key Tester icon">

# Key Tester

**A button tester for the Nintendo DS and 3DS with a glowing phosphor-terminal look.**

Every press is counted, logged and lit up on both screens, with a click. On 3DS the top screen is in stereoscopic 3D.

[![Download](https://img.shields.io/github/v/release/antoxa2584x/keytester-rg?label=download&color=6bff8f&labelColor=070b08)](https://github.com/antoxa2584x/keytester-rg/releases/latest)
![Platform](https://img.shields.io/badge/platform-DS%20%7C%20DSi%20%7C%203DS%20%7C%20New%203DS-6be4ff?labelColor=070b08)
![Built with](https://img.shields.io/badge/built%20with-devkitARM%20%2B%20libnds%20%2B%20libctru-ffb347?labelColor=070b08)
[![License: MIT](https://img.shields.io/badge/license-MIT-f0f0f0?labelColor=070b08)](LICENSE)

<img src="docs/hero.png" alt="Key Tester in green, amber and cyan phosphor">

</div>

## Features

| | |
|---|---|
| **Press counter** | A 6-digit total, the last key pressed, and a count for each of the 12 buttons |
| **Live held keys** | Shows every button held at once, handy for spotting ghosting or worn contacts |
| **Touch test** | A crosshair and coordinates follow the stylus |
| **Event log** | The last five events type themselves out like a terminal |
| **Click sound** | A short mechanical tick, panned left or right to where the button sits, with a slightly different pitch per key |
| **CRT effects** | Scanlines, glow, afterglow on released buttons, a ring on each press, flicker, power-on animation |
| **4 phosphors** | Green, amber, cyan and white |
| **Sticks on 3DS** | Circle Pad and C-stick gauges with a fading trail and raw X/Y/radius readings, plus ZL/ZR counters, for checking drift and range. In 3D the knob rises as you push it |
| **3D on 3DS** | The top screen is split into depth layers that follow the 3D slider: the log sinks into the screen and the counter pops out, jumping further forward on each press |

<div align="center">
<img src="docs/demo.gif" width="420" alt="Key Tester running">
</div>

## Controls

| Input | Action |
|---|---|
| Any button | Counted, logged, clicks |
| Tap **CLR** | Reset all counters |
| Tap **PHOS** | Next phosphor colour |
| Tap **SND** | Mute / unmute the click |
| Hold **START + SELECT** (1.5 s) | Exit to the loader |

<img src="docs/exit.png" width="260" align="right" alt="Exit progress bar">

## Install

Download from the [latest release](https://github.com/antoxa2584x/keytester-rg/releases/latest):

| Console | File | How |
|---|---|---|
| DS / DSi | `keytester.nds` | Flashcart, TWiLight Menu++ or nds-bootstrap; emulators: [melonDS](https://melonds.kuribo64.net/), DeSmuME |
| 3DS / 2DS / New 3DS | `keytester.3dsx` | Copy to `sdmc:/3ds/` and start it from the Homebrew Launcher |

The `.nds` also runs on 3DS through TWiLight Menu++, but only the `.3dsx` has the 3D top screen.

<br clear="right">

## 3DS version

<img src="docs/3ds.png" width="430" align="right" alt="3DS version, top screen shown as a red/cyan anaglyph">

The same tester, built natively with libctru:

- **Stereoscopic 3D top screen.** The header and log sit 6 px into the screen, the key grid just behind it, and the counter 5 px in front, jumping out another 5 px when you press a key. Depth follows the 3D slider; with the slider down it is flat. (The screenshot shows the two eyes as a red/cyan anaglyph.)
- **Sticks and ZL/ZR.** The top screen's side margins show the analog controls where they sit on the console: ZL and the Circle Pad on the left, ZR and the C-stick on the right. Each gauge draws the knob with a fading trail, plus the raw X/Y readings and how far it's pushed (R%), which makes drift and short range easy to spot. With 3D on, the knob rises out of the screen the further you push the stick (its trail hangs halfway), like a joystick tilting toward you. ZL/ZR presses are counted like every other key. On an original 3DS the C-stick and ZL/ZR panels show "NEW 3DS" and stay dimmed.
- **Pixel-perfect.** The 256×192 picture is shown 1:1 in the middle of both screens, framed by a dim bezel, rather than blurrily stretched.
- **New 3DS** runs it at 804 MHz.
- **Click sound** needs the DSP firmware dump (`sdmc:/3ds/dspfirm.cdc`, made by DSP1). Without it the app runs silently.
- Exit with **START + SELECT** or the HOME button.

<br clear="right">

## Build from source

Needs [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the `nds-dev` group (devkitARM + libnds 2.x) for DS, and `3ds-dev` (libctru) for 3DS.

```sh
bash build.sh        # both: keytester.nds and 3ds/keytester.3dsx
bash build.sh nds    # DS only  (same as: make)
bash build.sh 3ds    # 3DS only (same as: make -C 3ds)
```

On Windows, build inside WSL:

```sh
wsl -d Ubuntu --cd /mnt/c/path/to/keytester-rg -- bash build.sh
```

### PC preview

The UI code doesn't depend on either console, so the screens can be rendered on a PC with scripted input:

```sh
gcc -O2 -Iinclude tools/preview.c source/common/*.c -o build-host/preview -lm
gcc -O2 -D__3DS__ -Iinclude tools/preview.c source/common/*.c -o build-host/preview3ds -lm
build-host/preview out.ppm 120 0          # frames, scenario 0-3
build-host/preview3ds out.ppm 104 0 3d    # top screen left + right eye
build-host/preview3ds out.ppm 104 0 sides # 3DS stick / ZL / ZR panels
python tools/make_screenshots.py          # regenerates everything in docs/
```

## How it works

Each frame is drawn in main RAM as phosphor intensities (0–15), mixed so overlapping light adds up. The shared code doesn't know which console it runs on; a small entry point per console turns intensities into colours through a 32-entry palette, with the second half dimmed for the scanlines. Changing phosphor colour or flickering only rewrites the palette.

- **DS:** both screens are 8-bit bitmaps, double-buffered in VRAM. A frame is copied to the hidden page and shown at the next vblank, so the picture never tears.
- **3DS:** the top screen is drawn as three depth layers. Each eye's image merges them with a horizontal shift scaled by the 3D slider, then both go to the RGB565 framebuffers.

| Path | What |
|---|---|
| `source/common/ui.c` | Tester state, both screens, 3DS stick panels, 3D layer depths |
| `source/common/gfx.c` | Intensity renderer, palette, scanline pass, stereo compositing |
| `source/common/click.c` | Synthesises the click sound |
| `source/common/fonts.c` | Generated by `tools/gen_fonts.py` from VT323 |
| `source/nds/main.c` | DS: video setup, input, page flips, sound |
| `source/3ds/main.c` | 3DS: stereo top screen, side panels, sticks, framebuffers, touch, ndsp sound |
| `3ds/Makefile` | 3DS build (`3ds/icon.png` is its 48×48 icon) |
| `tools/gen_icon.py` | Draws both menu icons |
| `tools/preview.c` | PC renderer for screenshots |

## License

[MIT](LICENSE). The bundled VT323 font keeps its own SIL Open Font License.

## Credits

- Font: [VT323](https://fonts.google.com/specimen/VT323) by Peter Hull, SIL Open Font License 1.1 (`tools/fonts/OFL.txt`)
- Built with [devkitPro](https://devkitpro.org/) devkitARM, libnds and libctru

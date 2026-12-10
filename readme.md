# Tetris AI effect usermod

This usermod adds a self-playing Tetris game as an 'effect' to [WLED](https://github.com/wled/WLED). It requires WLED 16.0 or newer (usermods as PlatformIO libraries) and a 2D matrix set-up. The effect was tested on an ESP32 4MB with a WS2812B 16x16 matrix.

PHOTOSENSITIVE EPILEPSY WARNING: By default the effect features a flashing animation on line clear. This can be disabled
from the usermod settings page in WLED (`noFlashOnClear`, or `lineClearDelay` 0).

Licensed under the [EUPL-1.2](LICENSE), like WLED.

## Installation

### Web installer (no compiling)

**https://muebau.github.io/wled-usermod-tetrisai/** installs the latest official WLED release (with AudioReactive) plus this usermod on an ESP32 or ESP8266 with 4 MB flash, directly from Chrome or Edge. The [releases](https://github.com/muebau/wled-usermod-tetrisai/releases) contain the same firmware for WLED's OTA update page.

### Your own build

Add the usermod to your build in `platformio_override.ini` in the WLED folder:

```ini
[env:esp32dev_tetrisai]
extends = env:esp32dev
custom_usermods =
  ${env:esp32dev.custom_usermods}
  wled-usermod-tetrisai = https://github.com/muebau/wled-usermod-tetrisai.git
```

Then build this environment, e.g. with `pio run -e esp32dev_tetrisai` or by selecting `esp32dev_tetrisai` in the PlatformIO environment selector.

Coming from the `TetrisAI_v2` usermod that was part of the WLED repository? Replace `TetrisAI_v2` in `custom_usermods` with the entry above. The usermod settings are stored under the new name `TetrisAI` and start with their defaults: if you had disabled the line clear flashing, set `noFlashOnClear` again.

Append `#<tag>` to the URL to use a specific release. For local development, clone this repository next to WLED and use `symlink:///absolute/path/to/wled-usermod-tetrisai` instead of the URL.

The effect will then become available under the name 'Tetris AI'. If you are running out of flash memory, use a different memory layout (e.g. [WLED_ESP32_4MB_256KB_FS.csv](https://github.com/wled/WLED/blob/main/tools/WLED_ESP32_4MB_256KB_FS.csv)):

```ini
board_build.partitions = tools/WLED_ESP32_4MB_256KB_FS.csv
```

## Usage

It is best to set the background color to black 🖤, the border color to light grey 🤍, the game over color (foreground) to dark grey 🩶, and color palette to 'Rainbow' 🌈.

### Sliders and boxes

#### Sliders

* speed: speed the game plays (at maximum speed the game over screen is shown at once, useful for very large grids)
* look ahead: how many pieces is the AI allowed to know the next pieces (0 - 2)
* intelligence: how good the AI will play
* Rotate color: make the colors shift (rotate) every few moves
* Mistakes free: how many good moves between mistakes (if enabled, 0 = every move is a mistake)

#### Checkboxes

* show next: if true, a space of 5 pixels from the right will be used to show the next pieces. Otherwise the whole segment is used for the grid. Has no effect with a look ahead of 0, as there are no next pieces to show.
* show border: if true an additional column of 1 pixel is used to draw a border between the grid and the next pieces (only together with show next)
* mistakes: if true, the worst decision will be made every few moves instead of the best (see above).

### Usermod settings

* noFlashOnClear: show complete lines in grey instead of flashing them before they are removed
* lineClearDelay: how long complete lines are shown before they are removed, in milliseconds (default 750). 0 removes them at once, without flashing.
* beamWidth: 0 (default) lets the AI look in all corners: every move of every known piece is rated. 1 - 8 makes the AI follow only this many of the best moves of each piece it looks ahead, which is much faster on wide grids with a look ahead of 2 but plays slightly worse.

## Best results

 If the speed is set to be a little bit faster than a good human could play with maximal intelligence and very few mistakes it makes people furious/happy at a party 😉.

## Limits
The game grid is limited to a maximum width of 32 and a maximum height of 251 due to the internal structure of the code. On very narrow segments the grid is at least 2 columns wide; the 'next' section gets clipped then. The canvas of the effect will be centred in the segment if the segment exceeds the maximum width or height.

The whole game lives in the effect data of the segment: about 0.6 KB plus (height + 4) × (width + 4 × (look ahead + 2)) bytes. On ESP8266 the effect data of all segments together is limited to 6 KB, so grids larger than about 32×100 are not possible there.

## Development

The game logic (all headers) does not depend on WLED. `test/host_test.cpp` plays many games on a PC with the address and undefined behaviour sanitizers:

```sh
g++ -std=gnu++11 -g -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=all -I. test/host_test.cpp -o host_test && ./host_test
```

Add `-DTETRISAI_SHAPES_IN_FLASH` to test the variant used on ESP8266, which keeps the piece shapes in flash and copies them when needed.

`test/benchmark.cpp` measures stones (AI decisions) and complete games per second:

```sh
g++ -std=gnu++11 -O2 -I. test/benchmark.cpp -o benchmark && ./benchmark
```

The GitHub workflow runs the host test (C++11, the oldest standard used by WLED builds, and C++17 with `-DTETRISAI_SHAPES_IN_FLASH`, as on ESP8266) and builds the usermod against WLED `main` and `16_x`.

## Performance

Stones per second on a PC (Intel i7-8650U, one core), measured with `test/benchmark.cpp`. For comparison: the [JavaScript Tetris AI](https://github.com/LeeYiyuan/tetrisai) by Yiyuan Lee with the same heuristic (Node.js 20), and this usermod as it was in WLED 0.15.

| Grid / look ahead | JavaScript | WLED 0.15 version | now |
|---|---|---|---|
| 10×20 / 2 | 56 | 5,797 | 69,341 |
| 10×20 / 3 | 1.7 | 273 | 3,465 |
| 10×16 / 2 (16x16 matrix with preview) | 66 | 6,863 | 70,022 |
| 32×32 / 3 | about 0.01 | 3.7 | 86 |

On an ESP32 with a 16x16 matrix and look ahead 3, a stone took up to 2.6 s before (WLED was blocked meanwhile); now it takes at most about 90 ms, spread over several frames.

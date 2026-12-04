# Firmware

Runs on the Elecrow CrowPanel Advanced 5" ESP32-P4 (800x480, GT911 touch). ESP-IDF + LVGL 9. Wi-Fi comes through the onboard ESP32-C6 (ESP-Hosted).

**Status:** firmware `0.15.0` was built with ESP-IDF v5.5.1 and flashed over USB on 2026-12-04. The serial monitor confirmed boot on ESP32-P4 revision v1.3, ESP-Hosted connection to the C6, Wi-Fi, and OTA status `up to date`. The current reminder change is flashed locally; its visual behavior still needs device acceptance testing. No new OTA release was published. `main/bsp.c` brings up the screen, touch, backlight and Wi-Fi using the pins and timings from Elecrow's published sources for this board. Two consoles are paired.

## Known issue: Wi-Fi chip startup on early P4 boards

Boards with ESP32-P4 silicon v1.x (the boot log says `chip revision: v1.3`) can crash in a loop while ESP-Hosted starts the C6 Wi-Fi chip, before `app_main` (`assert failed: vApplicationGetIdleTaskMemory` or `esp_startup_start_app`). It hit the reference board on 2026-10-05 with firmware that had worked the day before. Fixed in 0.11.4 (0.11.5 for the full fix) by keeping ESP-Hosted's transport buffers in PSRAM (`CONFIG_ESP_HOSTED_MEMPOOL_PREFER_SPIRAM`) and running the SDIO link at 20 MHz. PSRAM stays at 200 MHz: at 80 MHz the RGB panel cannot read its frame buffer fast enough and the picture drifts sideways. Background: Elecrow CrowPanel 5" P4 issue #3, esp-hosted #657, esp-hosted-mcu #167. The C6 still runs its factory ESP-Hosted firmware, which is older than the host side; updating it over SDIO is the longer-term fix.

## Layout

| Path | What |
|---|---|
| `main/ui_game.c` | Game screen: 480x480 board, 320 px panel, tap to move, promotion picker, flip, menu |
| `main/ui_screens.c` | Wi-Fi setup, pairing, idle screens |
| `main/chess_pos.c` | FEN parsing, check detection, legal-move lookup. No LVGL |
| `main/api.c` | Device API client (`../protocol/API.md`) |
| `main/pieces_store.c` | Downloads the 12 piece PNGs from `board-pieces` into PSRAM |
| `main/store.c` | Wi-Fi and device token in NVS |
| `main/bsp.c` | Hardware bring-up: power rails, I2C, backlight MCU, 800x480 RGB panel, GT911 touch, Wi-Fi via the C6. The only hardware-specific file |
| `main/theme.h` | Generated colors. Do not edit |
| `main/fonts/` | Generated LVGL fonts (Sora, VT323, Bungee, all OFL) |
| `tools/preview/` | Desktop renderer for the screens |

## Colors and pieces come from the website

- `theme.h` is generated from the website's `src/styles/v2.css` by `npm run board:theme` in the endgames repo. Never hand-copy colors.
- Pieces come from the `board-pieces` endpoint, which resizes the same art the website draws.
- Fonts: `./fonts/build-fonts.sh` converts the TTFs in `fonts/src` (needs Node). OFL license files sit next to them.

## Preview on a desktop

```
cd firmware/tools/preview
./render.sh
```

Needs cmake, a C compiler and git. Writes PNGs to `docs/screenshots/`. The 12 piece PNGs in `tools/preview/pieces/` come from `npm run board:preview-pieces` (default set only).

## Build for the board

Install ESP-IDF tools once, using the Python version that will be active when you build:

```
cd ~/esp/esp-idf
./install.sh esp32p4
```

For each new terminal, activate the same ESP-IDF environment before building:

```
. $IDF_PATH/export.sh          # ESP-IDF v5.5.x; use the Python version selected during install
cd ~/Desktop/Vibecoding/endgames-board/firmware
idf.py set-target esp32p4
idf.py build
```

**USB ports:** the board has two Type-C ports. `J1 / USB1` connects to the CH340K and is used for firmware download and serial logging. `USB2` connects to the P4's native USB/TinyUSB interface and is not the UART flash port. On macOS, the CH340 port appears as `/dev/cu.wchusbserial*`.

Flash and open the serial monitor using the detected CH340 port:

```
idf.py -p /dev/cu.wchusbserialXX flash monitor
```

If the Python version used in a terminal differs from the one used to configure `build/`, run `idf.py fullclean`, then rebuild from the currently activated ESP-IDF environment. Versions verified here: ESP-IDF 5.5.1, LVGL 9.2.2, esp_lvgl_port 2.6.x (newer esp_lvgl_port needs a newer IDF and LVGL).

Never commit Wi-Fi passwords or the device token. `main/secrets.h` and `.env*` are gitignored.

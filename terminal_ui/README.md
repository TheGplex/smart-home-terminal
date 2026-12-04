# terminal_ui: user interface

LVGL 8.3 on a 2.8" ILI9341 (240x320, portrait), operated with a rotary
encoder. Runs in the Wokwi simulator in VS Code and unchanged on the real
LOLIN32 with the display.

Screens:

- **Home:** title, status line, "Present card" with the people logged in
  here, and a menu (Contacts, Log out, Status, Settings)
- **Contacts:** everyone except the people logged in here.
  Green phone = logged in, grey envelope = offline
- **Person:** where they are logged in; "Call" only when logged in,
  "Voice message" always
- **Call / Voice message:** Hang up, or Send / Cancel
  (still a demo until SIP and mailboxes are in place)
- **Log out:** only the people logged in at this terminal
- **Status, Settings:** connections, brightness
- **Result:** shown full screen for 3 s on top of any screen: Welcome,
  Goodbye, Enrolled, Sent, Denied, no connection

## Running in the simulator

1. Install the **Wokwi Simulator** extension in VS Code.
2. `F1` → **Wokwi: Request a new License** and confirm in the browser
   (free Wokwi account).
3. Open the `terminal_ui` folder in VS Code and build it
   (PlatformIO, environment `esp32dev`).
4. Open `diagram.json` or `F1` → **Wokwi: Start Simulator**.

In the simulator:

- Turning the encoder (mouse over the encoder, arrow keys, or clicking the
  arrows) selects a menu entry; clicking the encoder button confirms.
- Until RFID and MQTT are integrated, `main.cpp` simulates the central server
  with four demo people. Commands in the Wokwi terminal:

| Command         | Effect                                            |
|-----------------|---------------------------------------------------|
| `ok <name>`     | card: person logs in here (Welcome)               |
| `bye <name>`    | card: person logs out (Goodbye)                   |
| `online <name>` | person logs in at another terminal                |
| `away <name>`   | person goes offline                               |
| `deny`          | card denied                                       |
| `offline`       | no connection to the server                       |

A first name is enough, e.g. `online Mia`.

## Wiring

Same in the simulator (`diagram.json`) and on the real LOLIN32. The
ESP32-S3 pins (environment `esp32s3`) are listed in
[`docs/hardware.md`](../docs/hardware.md).

| Display (ILI9341) | ESP32  |   | Encoder (KY-040) | ESP32 |
|-------------------|--------|---|------------------|-------|
| VCC, LED          | 3V3    |   | VCC              | 3V3   |
| GND               | GND    |   | GND              | GND   |
| SCK               | GPIO18 |   | CLK              | GPIO32 |
| MOSI (SDI)        | GPIO23 |   | DT               | GPIO33 |
| MISO (SDO)        | GPIO19 |   | SW               | GPIO25 |
| CS                | GPIO15 |   |                  |       |
| DC (RS)           | GPIO16 |   |                  |       |
| RESET             | GPIO17 |   |                  |       |

Display and RC522 will share SCK/MOSI/MISO, each with its own CS
(RC522: GPIO5).

## Structure

| File          | Purpose                                              |
|---------------|------------------------------------------------------|
| `src/hal`     | connects TFT_eSPI and the encoder to LVGL            |
| `src/ui`      | screens. Interface to the rest of the firmware: `setPeople()` (presence from the Pi), `showResult()` (card result), handlers for call, voice message, logout, brightness |
| `src/main.cpp`| demo server and console commands                     |

LVGL and TFT_eSPI are configured entirely via `build_flags` in
`platformio.ini`; there is no `lv_conf.h` and no `User_Setup.h`.

## Known limits

- The real encoder's contacts bounce. If the counter jumps, the ISR needs
  debouncing.

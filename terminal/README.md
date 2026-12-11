# terminal: terminal firmware

Card reader, display and the connection to the central server on the Pi in
one firmware. It replaces the two earlier projects `NFC_DB` (card reader and
MQTT, console only) and `terminal_ui` (user interface with demo data), which
stay in the repository as a reference until this firmware runs on the real
hardware.

## Structure

Each part is a library in `lib/` with a small interface. Only `src/` knows
all of them and wires them together.

```
          src/main.cpp  (wiring, console commands, status)
                 |
            src/app      terminal logic: card -> server -> display
           /     |     \
   lib/ui    lib/central   lib/hal        lib/rfid
   screens   server client  display,      RC522
   (LVGL)    (non-blocking) encoder,
                 |          buttons,
          lib/protocol      backlight
          MQTT messages
                 |
   lib/net (MQTT over TLS)  or  lib/demo (stand-in for the Pi in Wokwi)
```

| Library | Purpose | Depends on |
|---|---|---|
| `protocol` | builds and parses the MQTT messages (`pi_server/docs/protocol.md`) | ArduinoJson |
| `central` | card check, logout, presence; answers arrive later via callbacks, 3 s timeout | protocol |
| `net` | WLAN and MQTT over TLS to the Pi, implements `central::Transport` | central, PubSubClient |
| `demo` | answers like the Pi without a network, implements `central::Transport` | central |
| `rfid` | RC522, UIDs, self-healing when the chip hangs | MFRC522 |
| `hal` | ILI9341 via TFT_eSPI, encoder, buttons, backlight, LVGL setup | LVGL, TFT_eSPI |
| `ui` | all screens, no hardware or network code | LVGL |
| `src/app` | connects reader, server client and screens | central, ui, hal |
| `src/console` | serial console with registered commands | — |

`protocol`, `central` and `demo` are plain C++ and are tested on the PC.

The card check no longer blocks: while the terminal waits for the Pi, the
display keeps running. A second card during a check is ignored.

## Build environments

| Environment | Board | Server | Card reader |
|---|---|---|---|
| `lolin32` (default) | LOLIN32 prototype | Pi via MQTT/TLS | RC522 |
| `esp32s3` | ESP32-S3 with the final pins | Pi via MQTT/TLS | RC522 |
| `wokwi` | ESP32 in the Wokwi simulator | demo server | none (console) |
| `native` | PC | — | unit tests only |

Pins for all boards: [`docs/hardware.md`](../docs/hardware.md). Display and
RC522 share one SPI bus with separate CS lines.

## Credentials

As in `NFC_DB`: copy `include/secrets.example.h` to `include/secrets.h` and
fill it in, and put the Pi's CA certificate into `include/mqtt_ca.h`
(`sudo pi_server/deploy/ca-header.sh` on the Pi). The files from `NFC_DB/include`
can simply be copied. Both are in `.gitignore`. The `wokwi` build needs neither.

## Build and flash

```
pio run -e lolin32 -t upload
pio device monitor
```

Simulator: build `-e wokwi`, then **Wokwi: Start Simulator** (`wokwi.toml`
points to this build).

Unit tests on the PC (needs a C++ compiler such as MinGW on Windows):

```
pio test -e native
```

## Console (115200 baud)

| Command | Effect |
|---|---|
| `status` | WLAN, MQTT, reader |
| `presence` | all employees: where logged in, or offline |
| `logout ID` | log a person out at this terminal |
| `reader` | check and restart the RC522 (not in `wokwi`) |
| `help` | all commands |

Only in `wokwi`, instead of a card reader:

| Command | Effect |
|---|---|
| `card NAME` | present the card of a demo person (first name is enough): logs in here, or out if already here |
| `deny` | present an unknown card |
| `online NAME` / `away NAME` | person logs in at another terminal / goes offline |
| `net off` / `net on` | lose / regain the connection to the server |

## Buttons (ESP32-S3)

| Button | Effect |
|---|---|
| Back | one level up; hangs up a call, cancels a voice message, closes a result |
| Call | calls the person on the person screen (if logged in), hangs up during a call |

## Not yet implemented

Calls and voice messages (SIP, audio) and the climate sensor. The screens for
calls and voice messages exist; their actions are only logged on the console.

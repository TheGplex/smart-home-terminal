# Hardware reference

Single source of truth for parts, power and pin assignments. Both the
firmware (`platformio.ini` build flags) and the schematic follow this file.

**Rule:** a pin changes here first, then in the schematic and in
`platformio.ini` of every affected project, in the same commit if possible.

## Terminal parts

| Function | Part | Notes |
|---|---|---|
| MCU | ESP32-S3-WROOM-1-N16R8 | 16 MB flash, 8 MB octal PSRAM |
| Display | 2.8" SPI TFT, ILI9341, 240x320, no touch | AliExpress test units, arriving ~2026-12-22 |
| RFID | RC522 module (13.56 MHz) | 3.3 V only |
| Input | rotary encoder with push switch + 2 push buttons (Back, Call) | |
| Climate sensor | Sensirion SCD41 (CO₂, temperature, humidity) | I²C, 3.3 V, address 0x62 |
| Microphone | TDK MMICT5848-00-012 | I²S, 1.8 V |
| Mic supply | MIC5305-1.8YD5-TR LDO | 3.3 V → 1.8 V |
| Mic level shifter | Nexperia NXU0204PWJ | 3.3 V ↔ 1.8 V for the mic I²S lines |
| Amplifier | MAX98357AETE+T | I²S class D, 5 V supply |
| Speaker | PUI AS05208PS | |

Camera: dropped (not enough free pins; would need a separate module).

## Power

| Rail | Source | Consumers |
|---|---|---|
| +24 V | external 24 V power supply, DC jack J1 | DC/DC inputs |
| +5 V | Traco TSR 1-2450 | MAX98357 |
| +3V3 | Traco TSR 1-2433 | ESP32-S3, display, RC522, SCD41, level shifter (A side) |
| +1V8 | MIC5305 from +3V3 | microphone, level shifter (B side) |

## Pin assignment ESP32-S3 (final terminal and S3 DevKit)

Not usable on the N16R8: GPIO26–32 (flash), GPIO33–37 (octal PSRAM).
Kept free on purpose: GPIO0, 3, 45, 46 (strapping), GPIO19/20 (native USB),
GPIO43/44 (UART0, flash header).

| Function | GPIO | Net / notes |
|---|---|---|
| SPI SCK | 12 | shared: display + RC522 |
| SPI MOSI | 11 | shared |
| SPI MISO | 13 | shared |
| Display CS | 10 | |
| Display DC | 9 | |
| Display RST | 8 | |
| Display backlight | 14 | PWM, drives a transistor (LED pin of the module) |
| RC522 SS (SDA) | 15 | |
| RC522 RST | 16 | |
| I²C SDA | 1 | SCD41, 10 kΩ pull-up if the module has none |
| I²C SCL | 2 | |
| Amp BCLK | 4 | I2S0 |
| Amp LRCLK | 5 | I2S0 |
| Amp DIN | 6 | I2S0 |
| Amp SD_MODE | 7 | high = on (also selects channel via resistor), low = shutdown |
| Mic CLK | 41 | I2S1, via NXU0204 |
| Mic WS | 42 | I2S1, via NXU0204 |
| Mic DATA | 47 | I2S1, via NXU0204 |
| Encoder A (CLK) | 17 | internal pull-up |
| Encoder B (DT) | 18 | internal pull-up |
| Encoder switch | 21 | active low, internal pull-up |
| Button Back | 39 | active low, internal pull-up |
| Button Call | 40 | active low, internal pull-up |
| USB D− / D+ | 19 / 20 | native USB: flashing and serial console |
| UART0 TX / RX | 43 / 44 | flash header J2 |
| free | 38, 48 | |

Buttons and the encoder switch go to GND; the firmware debounces in software.

## Pin assignment LOLIN32 (prototype, classic ESP32)

Used for development until the S3 boards are wired up.

| Function | GPIO |
|---|---|
| SPI SCK / MOSI / MISO | 18 / 23 / 19 |
| Display CS / DC / RST | 15 / 16 / 17 |
| RC522 SS / RST | 5 / 22 |
| Encoder A / B / switch | 32 / 33 / 25 |

No buttons, audio or sensor on the prototype. The Wokwi simulation
(`terminal_ui/diagram.json`) uses the same pins.

## Open points

- Schematic: replace the ESP32-WROOM-32 symbol with the ESP32-S3-WROOM-1-N16R8.
- Schematic: connect RC522, display connector, encoder, buttons, microphone
  (LDO + level shifter) and the MAX98357 inputs to the pins above.
- Schematic: USB connector on GPIO19/20 for flashing (J2 stays as a backup).
- Backlight transistor and resistor values.
- MAX98357 GAIN and SD_MODE resistors (gain and channel selection).
- Encoder debouncing (RC filter on the board or software only).

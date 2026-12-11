# Hardware reference

Single source of truth for parts, power and pin assignments. Both the
firmware (`platformio.ini` build flags) and the schematic follow this file.

**Rule:** a pin changes here first, then in the schematic and in
`platformio.ini` of every affected project, in the same commit if possible.

## Terminal parts

| Function | Part | Notes |
|---|---|---|
| MCU | ESP32-S3-WROOM-1-N16R8 | 16 MB flash, 8 MB octal PSRAM |
| Display | 2.8" SPI TFT, ILI9341, 240x320, no touch | AliExpress test units, arriving 2026-12-16 to 22 |
| RFID | RC522 module (13.56 MHz) | 3.3 V only |
| Input | rotary encoder with push switch + 2 push buttons (Back, Call) | |
| Climate sensor | Sensirion SCD41 (CO₂, temperature, humidity) | I²C, 3.3 V, address 0x62 |
| Microphone | TDK InvenSense ICS-43434 | I²S, 1.65–3.63 V, runs directly on 3V3. Obsolete: buy 5–10 from remaining stock (DigiKey) |
| Amplifier | MAX98357AETE+T | I²S class D, 5 V supply |
| Speaker | PUI ASE02808MR-LW150-R | 8 Ω, 2 W, enclosed, 31 × 28 × 14.8 mm, 150 mm leads to JST PH |
| Power/Flash/USB | USB-C receptacle (USB 2.0) + USBLC6-2SC6 ESD | 5 V supply and native USB on GPIO19/20 |
| 3V3 regulator | Traco TSRN 1-0525SM, trimmed to 3.3 V | input 3–5.5 V, 1 A, SMD |
| Backlight switch | AO3401A P-MOSFET (proposed) | high side, 3V3 → display LED pin |

Camera: dropped (not enough free pins; would need a separate module).

## Power

| Rail | Source | Consumers |
|---|---|---|
| +5V | USB-C VBUS (5 V / 3 A power supply), via PTC fuse | MAX98357, Traco input |
| +3V3 | Traco TSRN 1-0525SM (input 3–5.5 V, 1 A), trimmed from 2.5 V to 3.3 V | ESP32-S3, display, RC522, SCD41, microphone |

The TSRN 1-0525SM is used instead of the TSRN 1-2433SM because the 3.3 V model
needs at least 4.6 V at its input, which USB (4.75 V minimum, minus fuse and
cable) does not guarantee under load.

- **Trim:** 51.1 kΩ from Trim (pin 6) to GND. Traco formula
  RU = 40.75 / (Vo − 2.5) kΩ gives Vo = 3.30 V. Trim open = 2.5 V.
- **Pins (SMD10):** 1 Vin, 5 Vout, 6 Trim, 7 + 9 GND, 10 Remote on/off
  (open = on, < 0.8 V = off). Pin 10 stays open.
- **Capacitors:** none required by Traco (internal filters, max. 470 µF load).
  10 µF/16 V at the input against the 100 mA reflected ripple, 10 µF at the
  output, 22 µF + 100 nF at the module.
- **Limits:** full load up to 55 °C, −1.7 %/K above. Output ripple 50 mVp-p max.
  Short-circuit proof, no minimum load. **Reflow peak max. 245 °C.**
- **Input protection:** PTC Bourns MF-MSMF200-2 in VBUS, TVS SMF5.0A after it,
  10 µF/16 V at the connector. 5.1 kΩ from CC1 and CC2 to GND so USB-C power
  supplies switch on VBUS.

Budget (worst case peaks): 3V3 ~0.9 A (ESP32-S3 ~500 mA, SCD41 205 mA,
RC522 < 100 mA, backlight ~60–80 mA, to be measured), average 0.3–0.45 A.
5 V ~1.5 A peak including the amplifier, so the power supply needs 5 V / 3 A.
A laptop USB port (0.5–0.9 A) can cause brownouts at full volume with WLAN.

## Pin assignment ESP32-S3 (final terminal and S3 DevKit)

Not usable on the N16R8: GPIO26–32 (flash), GPIO33–37 (octal PSRAM).
Kept free on purpose: GPIO0, 3, 45, 46 (strapping), GPIO19/20 (native USB),
GPIO43/44 (UART0, flash header).

| Function | GPIO | Net / notes |
|---|---|---|
| SPI SCK | 12 | shared: display + RC522 |
| SPI MOSI | 11 | shared |
| SPI MISO | 13 | RC522 only; display SDO via an unpopulated 0 Ω jumper (see notes) |
| Display CS | 10 | |
| Display DC | 9 | |
| Display RST | 8 | |
| Display backlight | 14 | PWM, gate of the AO3401A: **low = on**, 10 kΩ pull-up keeps it off during boot |
| RC522 SS (SDA) | 15 | |
| RC522 RST | 16 | |
| I²C SDA | 1 | SCD41, 10 kΩ pull-up if the module has none |
| I²C SCL | 2 | |
| Amp BCLK | 4 | I2S0 |
| Amp LRCLK | 5 | I2S0 |
| Amp DIN | 6 | I2S0 |
| Amp SD_MODE | 7 | via 634 kΩ: high = on, mono (L+R)/2; low = shutdown |
| Mic SCK | 41 | I2S1 |
| Mic WS | 42 | I2S1 |
| Mic SD | 47 | I2S1, 100 kΩ pull-down |
| Encoder A (CLK) | 17 | internal pull-up |
| Encoder B (DT) | 18 | internal pull-up |
| Encoder switch | 21 | active low, internal pull-up |
| Button Back | 39 | active low, internal pull-up |
| Button Call | 40 | active low, internal pull-up |
| USB D− / D+ | 19 / 20 | native USB: flashing and serial console |
| UART0 TX / RX | 43 / 44 | flash header J2 |
| Status LED | 38 | green 3 mm THT LED via 220 Ω to GND, high = on, visible through the enclosure |
| free | 48 | |

Buttons and the encoder switch go to GND; the firmware debounces in software.

## Circuit notes (checked against the datasheets)

- **Module:** 22 µF + 100 nF at 3V3, EN with 10 kΩ pull-up and 1 µF to GND,
  GPIO0 with 10 kΩ pull-up and a boot button, 499 Ω in series with UART0 TX
  (Espressif schematic checklist). GPIO47/48 run at 3.3 V on the N16R8 (1.8 V
  only on the R16V modules).
- **USB-C:** D− GPIO19, D+ GPIO20, 22 Ω series resistors near the module,
  5.1 kΩ from CC1 and CC2 to GND, USBLC6-2SC6 at the connector. Shield and
  mounting tabs to GND. VBUS is the
  +5V supply (see Power).
- **SPI MISO:** many RC522 clones keep driving MISO while SS is high. TFT_eSPI
  never reads from the display, so only the RC522 is connected to MISO.
- **MAX98357A:** 10 µF + 100 nF at VDD. SD_MODE through 634 kΩ (datasheet
  table 6 for 3.3 V logic) gives ~0.45 V with the internal 100 kΩ pull-down,
  which selects (L+R)/2. GAIN_SLOT open = 9 dB: full scale is then about
  3.6 V RMS, the limit at 5 V. Footprints for 100 kΩ to GND (15 dB) or to VDD
  (3 dB) stay unpopulated. LRCLK 8/16/32/44.1/48/88.2/96 kHz, BCLK 32/48/64 × LRCLK.
- **Microphone ICS-43434** (DS-000069 v1.2): VDD 1.65–3.63 V, inputs up to
  VDD + 0.3 V, so it connects directly to 3V3 and the GPIOs. Pins: 1 WS,
  2 LR (to GND = left channel, internal 100 kΩ pull-down), 3 GND, 4 SCK,
  5 VDD (100 nF X7R right at the pin), 6 SD (100 kΩ pull-down). Bottom port:
  sound hole in the PCB. Exactly 64 SCK per frame; 16 kHz = low-power mode
  (6.25–18.75 kHz, SCK 1.024 MHz, −26 dBFS, 230 µA). Data is 24 bit, MSB-first
  in a 32-bit slot. Standby: stop SCK and WS and hold them low. When washing
  the board keep water out of the port, no ultrasonic cleaning. The part is
  obsolete; the TDK T5848 is the successor but needs 1.8 V and a level shifter.
- **Encoder (proposed):** Bourns filter on A and B: 10 kΩ pull-up, 10 kΩ in
  series, 10 nF to GND. Encoder mounting tabs to GND (ESD from the metal shaft). Footprints for 10 kΩ + 100 nF on the switch and buttons.
- **Status LED:** Kingbright WP710A10SGC (3 mm, green) on GPIO38 through
  220 Ω (~5 mA). Through-hole so its height can match a hole or light pipe in
  the enclosure; hand-soldered after reflow.
- **3V3 bulk:** 100 µF/6.3 V X5R (1210) near the module in addition to
  22 µF + 100 nF, for simultaneous WLAN, SCD41 and RC522 peaks.
- **UART header J2:** 2 × 3, 2.54 mm (TX43, RX44, EN, IO0, 3V3, GND).
- **SCD41:** 10 kΩ I²C pull-up footprints, unpopulated if the module has its
  own. Keep it away from the converter, the ESP32 and the amplifier, ideally
  at a vent; set a temperature offset in the firmware.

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
  and the MAX98357 inputs to the pins above.
- Schematic: replace DC jack and both TSR converters with USB-C (J1) and the
  TSRN 1-0525SM; J2 stays as a UART backup.
- Measure the backlight current on the test displays (~2026-12-22): with an
  on-board transistor GPIO14 could drive the LED pin directly.
- Decide: display VCC 3.3 V or 5 V (module jumper J1).
- Firmware: `terminal` uses one SPI host for display and RC522 (the default
  port, not HSPI). On the S3 this has to be verified on real hardware: older
  TFT_eSPI/Arduino-core combinations crashed with the default port on the S3.

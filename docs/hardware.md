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
| Speaker | PUI AS05208PS | 8 Ω, 4.5 W rated, 51.5 × 51.5 × 30.3 mm |
| Flash/USB | USB-C receptacle (USB 2.0) + USBLC6-2SC6 ESD | native USB on GPIO19/20 |
| Backlight switch | AO3401A P-MOSFET (proposed) | high side, 3V3 → display LED pin |

Camera: dropped (not enough free pins; would need a separate module).

## Power

| Rail | Source | Consumers |
|---|---|---|
| +24 V | external 24 V power supply (≥ 0.5 A), DC jack J1 | DC/DC inputs, via fuse and reverse-polarity diode |
| +5 V | Traco TSR 1-2450SM (input 6.5–36 V, 1 A) | MAX98357 |
| +3V3 | Traco TSR 1-2433SM (input 4.75–36 V, 1 A) | ESP32-S3, display, RC522, SCD41, level shifter (A side) |
| +1V8 | MIC5305 from +3V3 | microphone, level shifter (B side) |

The schematic uses the SMD variants (TSR 1-xxxxSM); the parts list still says
TSR 1-xxxx (THT). Pick one before ordering.

Input protection (proposed): 1.25 A slow-blow fuse (Traco recommendation),
Schottky diode in series against reverse polarity, 47 µF/50 V electrolytic plus
10 µF/50 V X7R at the input. The electrolytic damps the voltage spike when the
supply is plugged in; the TSR is rated for 36 V maximum.

3V3 budget (worst case peaks): ESP32-S3 ~500 mA, SCD41 205 mA, RC522 < 100 mA,
backlight ~60–80 mA (to be measured). This fits the 1 A converter but leaves
little margin.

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

## Circuit notes (checked against the datasheets)

- **Module:** 22 µF + 100 nF at 3V3, EN with 10 kΩ pull-up and 1 µF to GND,
  GPIO0 with 10 kΩ pull-up and a boot button, 499 Ω in series with UART0 TX
  (Espressif schematic checklist). GPIO47/48 run at 3.3 V on the N16R8 (1.8 V
  only on the R16V modules).
- **USB-C:** D− GPIO19, D+ GPIO20, 22 Ω series resistors near the module,
  5.1 kΩ from CC1 and CC2 to GND, USBLC6-2SC6 at the connector. VBUS is not
  connected to +5V (open decision); flashing needs the 24 V supply.
- **SPI MISO:** many RC522 clones keep driving MISO while SS is high. TFT_eSPI
  never reads from the display, so only the RC522 is connected to MISO.
- **MAX98357A:** 10 µF + 100 nF at VDD. SD_MODE through 634 kΩ (datasheet
  table 6 for 3.3 V logic) gives ~0.45 V with the internal 100 kΩ pull-down,
  which selects (L+R)/2. GAIN_SLOT open = 9 dB: full scale is then about
  3.6 V RMS, the limit at 5 V. Footprints for 100 kΩ to GND (15 dB) or to VDD
  (3 dB) stay unpopulated. LRCLK 8/16/32/44.1/48/88.2/96 kHz, BCLK 32/48/64 × LRCLK.
- **Microphone T5848:** absolute maximum 1.98 V on VDD and all pins, so the
  LDO and level shifter are required. LR to GND (left channel), THSEL and WAKE
  unconnected, 100 kΩ pull-down on SD, 100 nF at VDD, 0.5–1 mm sound hole in
  the PCB. Clock: 2.0–3.7 MHz with 64 clocks per frame (high quality, e.g.
  48 kHz) or 600–800 kHz with 48 clocks per frame (low power, e.g. 16 kHz).
  No clocks while VDD is off.
- **MIC5305-1.8:** EN tied to VIN, 1 µF in, 2.2 µF out, 100 nF on BYP.
- **NXU0204PW:** two channels A→B, two channels B→A. VCCA = 3V3, VCCB = 1V8,
  OE to 3V3. GPIO41 → A1 → YB1 → SCK, GPIO42 → A2 → YB2 → WS,
  SD → B3 → YA3 → GPIO47, B4 to GND. Outputs are Hi-Z while either supply is off.
- **Encoder (proposed):** Bourns filter on A and B: 10 kΩ pull-up, 10 kΩ in
  series, 10 nF to GND. Footprints for 10 kΩ + 100 nF on the switch and buttons.
- **SCD41:** 10 kΩ I²C pull-up footprints, unpopulated if the module has its
  own. Keep it away from the converters, the ESP32 and the amplifier.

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
- Schematic: USB-C on GPIO19/20 for flashing (J2 stays as a backup, USB-C gets J3).
- Measure the backlight current on the test displays (~2026-12-22): with an
  on-board transistor GPIO14 could drive the LED pin directly.
- Decide: VBUS, THT or SMD converters, display VCC 3.3 V or 5 V.
- Firmware: the terminal_ui (HSPI) and NFC_DB (FSPI) use different SPI hosts on
  the same pins; a combined firmware has to use one.

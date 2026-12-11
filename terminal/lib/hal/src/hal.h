#pragma once

#include <stdint.h>

// Board layer: ILI9341 via TFT_eSPI, rotary encoder, optional buttons and
// backlight, connected to LVGL. Pins come from the build flags
// (TFT_*, ENC_*, BTN_*, TFT_BL_PIN), see docs/hardware.md.
namespace hal {

constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 320;

enum class Button { None, Back, Call };

// Initializes display, encoder, buttons and LVGL. Create widgets afterwards.
void begin();

// Call from loop(): LVGL tick and timers/drawing.
void loop();

// Debounced button press since the last call, or None.
// Always None on boards without buttons (LOLIN32, Wokwi).
Button takeButton();

// 10..100 %. No effect on boards without backlight control.
void setBrightness(uint8_t percent);

}  // namespace hal

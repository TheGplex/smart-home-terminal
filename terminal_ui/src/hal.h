#pragma once

// Connects LVGL to the hardware: ILI9341 via TFT_eSPI and the rotary encoder.
namespace hal {

constexpr int SCREEN_W = 240;  // portrait
constexpr int SCREEN_H = 320;

// Initializes display, encoder and LVGL. Create widgets afterwards.
void begin();

// Call from loop(): LVGL tick and timers/drawing.
void loop();

}  // namespace hal

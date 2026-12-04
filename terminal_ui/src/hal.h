#pragma once

// Verbindet LVGL mit der Hardware: ILI9341 über TFT_eSPI und Drehencoder.
namespace hal {

constexpr int SCREEN_W = 240;  // Hochformat
constexpr int SCREEN_H = 320;

// Initialisiert Display, Encoder und LVGL. Danach Widgets anlegen.
void begin();

// In loop() aufrufen: LVGL-Zeitbasis und Timer/Zeichnen.
void loop();

}  // namespace hal

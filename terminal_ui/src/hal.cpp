#include "hal.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

namespace hal {

namespace {

TFT_eSPI tft;

// Zeichenpuffer für 20 Zeilen. LVGL rendert in Streifen, das spart RAM.
constexpr uint32_t BUF_PIXELS = SCREEN_W * 20;
lv_disp_draw_buf_t drawBuf;
lv_color_t buf[BUF_PIXELS];
lv_disp_drv_t dispDrv;
lv_indev_drv_t indevDrv;

uint32_t lastTick = 0;

// Encoder: Die ISR zählt Rastungen, LVGL holt sie in encoderRead() ab.
volatile int32_t encSteps = 0;

void IRAM_ATTR onEncoderClk() {
  // Bei fallender Flanke an CLK gibt DT die Richtung an.
  encSteps += digitalRead(ENC_DT) ? 1 : -1;
}

void flush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* colors) {
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors(reinterpret_cast<uint16_t*>(&colors->full), w * h, true);
  tft.endWrite();
  lv_disp_flush_ready(drv);
}

void encoderRead(lv_indev_drv_t*, lv_indev_data_t* data) {
  noInterrupts();
  int32_t steps = encSteps;
  encSteps = 0;
  interrupts();

  data->enc_diff = static_cast<int16_t>(steps);
  data->state = digitalRead(ENC_SW) == LOW ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

}  // namespace

void begin() {
  tft.begin();
  tft.setRotation(0);  // Hochformat 240x320
  tft.fillScreen(TFT_BLACK);

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), onEncoderClk, FALLING);

  lv_init();
  lv_disp_draw_buf_init(&drawBuf, buf, nullptr, BUF_PIXELS);

  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = SCREEN_W;
  dispDrv.ver_res = SCREEN_H;
  dispDrv.flush_cb = flush;
  dispDrv.draw_buf = &drawBuf;
  lv_disp_drv_register(&dispDrv);

  lv_indev_drv_init(&indevDrv);
  indevDrv.type = LV_INDEV_TYPE_ENCODER;
  indevDrv.read_cb = encoderRead;
  lv_indev_t* encoder = lv_indev_drv_register(&indevDrv);

  // Alle danach erzeugten bedienbaren Widgets landen in dieser Gruppe
  // und lassen sich mit dem Encoder auswählen.
  lv_group_t* group = lv_group_create();
  lv_group_set_default(group);
  lv_indev_set_group(encoder, group);

  lastTick = millis();
}

void loop() {
  uint32_t now = millis();
  lv_tick_inc(now - lastTick);
  lastTick = now;
  lv_timer_handler();
}

}  // namespace hal

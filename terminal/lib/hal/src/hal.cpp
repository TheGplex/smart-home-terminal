#include "hal.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

namespace hal {

namespace {

TFT_eSPI tft;

// Draw buffer for 20 lines. LVGL renders in stripes, which saves RAM.
constexpr uint32_t BUF_PIXELS = SCREEN_W * 20;
lv_disp_draw_buf_t drawBuf;
lv_color_t buf[BUF_PIXELS];
lv_disp_drv_t dispDrv;
lv_indev_drv_t indevDrv;

uint32_t lastTick = 0;

// Encoder: the ISR counts detents, LVGL collects them in encoderRead().
volatile int32_t encSteps = 0;

void IRAM_ATTR onEncoderClk() {
  // On a falling edge of CLK, DT gives the direction.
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

// ---------- buttons (active low, software debounce) ----------

#if defined(BTN_BACK) && defined(BTN_CALL)
constexpr uint32_t DEBOUNCE_MS = 30;

struct Debounced {
  int pin;
  Button id;
  bool stable;  // true = pressed
  bool raw;
  uint32_t since;
};

Debounced buttons[] = {{BTN_BACK, Button::Back, false, false, 0},
                       {BTN_CALL, Button::Call, false, false, 0}};

void beginButtons() {
  for (Debounced& b : buttons) pinMode(b.pin, INPUT_PULLUP);
}

Button readButtons() {
  uint32_t now = millis();
  for (Debounced& b : buttons) {
    bool raw = digitalRead(b.pin) == LOW;
    if (raw != b.raw) {
      b.raw = raw;
      b.since = now;
    } else if (raw != b.stable && now - b.since >= DEBOUNCE_MS) {
      b.stable = raw;
      if (raw) return b.id;  // report on press
    }
  }
  return Button::None;
}
#else
void beginButtons() {}
Button readButtons() { return Button::None; }
#endif

// ---------- backlight ----------

#ifdef TFT_BL_PIN
constexpr uint8_t BL_CHANNEL = 0;
constexpr uint32_t BL_FREQ = 5000;
constexpr uint8_t BL_BITS = 8;

void writeBacklight(uint8_t percent) {
  uint32_t duty = (255u * percent) / 100u;
#ifdef TFT_BL_ACTIVE_LOW
  duty = 255u - duty;  // P-MOSFET: low = on
#endif
  ledcWrite(BL_CHANNEL, duty);
}

void beginBacklight() {
  ledcSetup(BL_CHANNEL, BL_FREQ, BL_BITS);
  ledcAttachPin(TFT_BL_PIN, BL_CHANNEL);
  writeBacklight(100);
}
#else
void beginBacklight() {}
void writeBacklight(uint8_t) {}
#endif

}  // namespace

void begin() {
  tft.begin();
  tft.setRotation(0);  // portrait 240x320
  tft.fillScreen(TFT_BLACK);
  beginBacklight();

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), onEncoderClk, FALLING);
  beginButtons();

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

  // All interactive widgets created afterwards go into this group
  // and can be selected with the encoder.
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

Button takeButton() {
  return readButtons();
}

void setBrightness(uint8_t percent) {
  if (percent < 10) percent = 10;
  if (percent > 100) percent = 100;
  writeBacklight(percent);
}

}  // namespace hal

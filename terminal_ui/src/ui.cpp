#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>

#include "hal.h"

namespace ui {

namespace {

constexpr uint32_t RESULT_SHOW_MS = 3000;

// Farben
const lv_color_t BG = lv_color_hex(0x101418);
const lv_color_t PANEL = lv_color_hex(0x1E2A36);
const lv_color_t TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t MUTED = lv_color_hex(0x8A97A3);
const lv_color_t OK_GREEN = lv_color_hex(0x1E8E3E);
const lv_color_t DENY_RED = lv_color_hex(0xC5221F);
const lv_color_t WARN_GREY = lv_color_hex(0x5F6368);

lv_obj_t* statusLabel;
lv_obj_t* overlay;
lv_obj_t* overlayIcon;
lv_obj_t* overlayTitle;
lv_obj_t* overlayText;
lv_timer_t* hideTimer;

void hideOverlay(lv_timer_t*) {
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  lv_timer_pause(hideTimer);
}

void onMenuClicked(lv_event_t* e) {
  const char* entry = static_cast<const char*>(lv_event_get_user_data(e));
  Serial.print("Menue: ");
  Serial.println(entry);  // println sendet \r\n, wie es Terminals erwarten
}

lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, const lv_font_t* font, lv_color_t color) {
  lv_obj_t* label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, color, 0);
  return label;
}

void buildHome(lv_obj_t* scr) {
  lv_obj_set_style_bg_color(scr, BG, 0);

  lv_obj_t* title = makeLabel(scr, "Smart-Home-Terminal", &lv_font_montserrat_20, TEXT);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

  statusLabel = makeLabel(scr, "", &lv_font_montserrat_14, MUTED);
  lv_obj_align(statusLabel, LV_ALIGN_TOP_MID, 0, 38);

  // Karte-auflegen-Feld
  lv_obj_t* card = lv_obj_create(scr);
  lv_obj_set_size(card, 220, 110);
  lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 64);
  lv_obj_set_style_bg_color(card, PANEL, 0);
  lv_obj_set_style_border_width(card, 0, 0);
  lv_obj_set_style_radius(card, 12, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t* cardIcon = makeLabel(card, LV_SYMBOL_DOWNLOAD, &lv_font_montserrat_28, TEXT);
  lv_obj_align(cardIcon, LV_ALIGN_TOP_MID, 0, 4);
  lv_obj_t* cardText = makeLabel(card, "Karte auflegen", &lv_font_montserrat_20, TEXT);
  lv_obj_align(cardText, LV_ALIGN_BOTTOM_MID, 0, -6);

  // Menü, mit dem Encoder bedienbar
  lv_obj_t* list = lv_list_create(scr);
  lv_obj_set_size(list, 220, 130);
  lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, -8);

  static const char* const entries[][2] = {
      {LV_SYMBOL_CALL, "Anrufen"},
      {LV_SYMBOL_WIFI, "Status"},
      {LV_SYMBOL_SETTINGS, "Einstellungen"},
  };
  for (const auto& entry : entries) {
    lv_obj_t* btn = lv_list_add_btn(list, entry[0], entry[1]);
    lv_obj_add_event_cb(btn, onMenuClicked, LV_EVENT_CLICKED, const_cast<char*>(entry[1]));
  }
}

void buildOverlay(lv_obj_t* scr) {
  overlay = lv_obj_create(scr);
  lv_obj_set_size(overlay, hal::SCREEN_W, hal::SCREEN_H);
  lv_obj_center(overlay);
  lv_obj_set_style_radius(overlay, 0, 0);
  lv_obj_set_style_border_width(overlay, 0, 0);
  lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);

  overlayIcon = makeLabel(overlay, "", &lv_font_montserrat_28, TEXT);
  lv_obj_align(overlayIcon, LV_ALIGN_CENTER, 0, -60);
  overlayTitle = makeLabel(overlay, "", &lv_font_montserrat_28, TEXT);
  lv_obj_align(overlayTitle, LV_ALIGN_CENTER, 0, -10);
  overlayText = makeLabel(overlay, "", &lv_font_montserrat_20, TEXT);
  lv_obj_set_width(overlayText, hal::SCREEN_W - 20);
  lv_obj_set_style_text_align(overlayText, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(overlayText, LV_ALIGN_CENTER, 0, 40);

  hideTimer = lv_timer_create(hideOverlay, RESULT_SHOW_MS, nullptr);
  lv_timer_pause(hideTimer);
}

}  // namespace

void begin() {
  lv_obj_t* scr = lv_scr_act();
  buildHome(scr);
  buildOverlay(scr);  // zuletzt erzeugt, liegt damit über allem
}

void showResult(Result result, const char* name) {
  lv_color_t color = WARN_GREY;
  const char* icon = LV_SYMBOL_WARNING;
  const char* title = "";
  const char* text = "";

  switch (result) {
    case Result::Granted:
      color = OK_GREEN;
      icon = LV_SYMBOL_OK;
      title = "Willkommen";
      text = name ? name : "";
      break;
    case Result::Enrolled:
      color = OK_GREEN;
      icon = LV_SYMBOL_PLUS;
      title = "Angelernt";
      text = name ? name : "";
      break;
    case Result::Denied:
      color = DENY_RED;
      icon = LV_SYMBOL_CLOSE;
      title = "Abgelehnt";
      text = "Karte nicht berechtigt";
      break;
    case Result::Offline:
      color = WARN_GREY;
      icon = LV_SYMBOL_WARNING;
      title = "Abgelehnt";
      text = "Keine Verbindung zur Zentrale";
      break;
  }

  lv_obj_set_style_bg_color(overlay, color, 0);
  lv_label_set_text(overlayIcon, icon);
  lv_label_set_text(overlayTitle, title);
  lv_label_set_text(overlayText, text);
  lv_obj_clear_flag(overlay, LV_OBJ_FLAG_HIDDEN);

  lv_timer_reset(hideTimer);
  lv_timer_resume(hideTimer);
}

void setStatus(const char* text) {
  lv_label_set_text(statusLabel, text);
}

}  // namespace ui

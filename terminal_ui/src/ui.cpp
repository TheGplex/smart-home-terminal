#include "ui.h"

#include <lvgl.h>

#include "hal.h"

namespace ui {

namespace {

constexpr uint32_t RESULT_SHOW_MS = 3000;
constexpr uint32_t SCREEN_ANIM_MS = 150;

// ---------- Farben ----------

const lv_color_t BG = lv_color_hex(0x101418);
const lv_color_t PANEL = lv_color_hex(0x1E2A36);
const lv_color_t TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t MUTED = lv_color_hex(0x8A97A3);
const lv_color_t OK_GREEN = lv_color_hex(0x1E8E3E);
const lv_color_t DENY_RED = lv_color_hex(0xC5221F);
const lv_color_t WARN_GREY = lv_color_hex(0x5F6368);

// ---------- Bildschirme ----------

// Jeder Bildschirm hat eine eigene Encoder-Gruppe. So springt der Fokus nie
// auf Bedienelemente eines gerade nicht sichtbaren Bildschirms.
struct Screen {
  lv_obj_t* obj = nullptr;
  lv_group_t* group = nullptr;
};

Screen home, status, settings, contacts, call;

lv_indev_t* encoder = nullptr;

CallHandler callHandler = nullptr;
HangupHandler hangupHandler = nullptr;
BrightnessHandler brightnessHandler = nullptr;

// Startseite
lv_obj_t* statusLabel;
// Status-Seite
lv_obj_t* infoValues[4];
// Einstellungen
lv_obj_t* brightnessValue;
// Anruf
lv_obj_t* callName;
// Ergebnis-Overlay
lv_obj_t* overlay;
lv_obj_t* overlayIcon;
lv_obj_t* overlayTitle;
lv_obj_t* overlayText;
lv_timer_t* hideTimer;

// Demo-Kontakte, bis die Liste vom Pi kommt
struct Contact {
  const char* id;
  const char* label;
};
const Contact CONTACTS[] = {
    {"zentrale", "Zentrale"},
    {"terminal2", "Buero"},
    {"terminal3", "Werkstatt"},
};

// ---------- Hilfsfunktionen ----------

lv_indev_t* findEncoder() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) {
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_ENCODER) return i;
  }
  return nullptr;
}

void show(Screen& s, bool back = false) {
  if (encoder) lv_indev_set_group(encoder, s.group);
  lv_scr_load_anim(s.obj, back ? LV_SCR_LOAD_ANIM_MOVE_RIGHT : LV_SCR_LOAD_ANIM_MOVE_LEFT,
                   SCREEN_ANIM_MS, 0, false);
}

lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, const lv_font_t* font, lv_color_t color) {
  lv_obj_t* label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, color, 0);
  return label;
}

// Legt einen leeren Bildschirm mit Titel an. Alle danach erzeugten
// Bedienelemente landen in dessen Encoder-Gruppe.
Screen makeScreen(const char* title) {
  Screen s;
  s.group = lv_group_create();
  lv_group_set_default(s.group);
  s.obj = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(s.obj, BG, 0);
  lv_obj_clear_flag(s.obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* t = makeLabel(s.obj, title, &lv_font_montserrat_20, TEXT);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 10);
  return s;
}

lv_obj_t* makePanel(lv_obj_t* parent, lv_coord_t h, lv_coord_t y) {
  lv_obj_t* p = lv_obj_create(parent);
  lv_obj_set_size(p, 220, h);
  lv_obj_align(p, LV_ALIGN_TOP_MID, 0, y);
  lv_obj_set_style_bg_color(p, PANEL, 0);
  lv_obj_set_style_border_width(p, 0, 0);
  lv_obj_set_style_radius(p, 12, 0);
  lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
  return p;
}

lv_obj_t* makeButton(lv_obj_t* parent, const char* text, lv_event_cb_t cb, lv_color_t color) {
  lv_obj_t* btn = lv_btn_create(parent);
  lv_obj_set_size(btn, 220, 44);
  lv_obj_set_style_bg_color(btn, color, 0);
  lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = makeLabel(btn, text, &lv_font_montserrat_20, TEXT);
  lv_obj_center(l);
  return btn;
}

// ---------- Ereignisse ----------

void goHome(lv_event_t*) { show(home, true); }

void onHomeMenu(lv_event_t* e) {
  Screen* target = static_cast<Screen*>(lv_event_get_user_data(e));
  show(*target);
}

void onContact(lv_event_t* e) {
  const Contact* c = static_cast<const Contact*>(lv_event_get_user_data(e));
  lv_label_set_text(callName, c->label);
  show(call);
  if (callHandler) callHandler(c->id);
}

void onHangupClicked(lv_event_t*) {
  if (hangupHandler) hangupHandler();
  show(contacts, true);
}

void onBrightnessChanged(lv_event_t* e) {
  lv_obj_t* slider = lv_event_get_target(e);
  uint8_t percent = static_cast<uint8_t>(lv_slider_get_value(slider) * 10);
  lv_label_set_text_fmt(brightnessValue, "%u %%", static_cast<unsigned>(percent));
  if (brightnessHandler) brightnessHandler(percent);
}

void hideOverlay(lv_timer_t*) {
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  lv_timer_pause(hideTimer);
}

// ---------- Aufbau ----------

void buildHome() {
  home = makeScreen("Smart-Home-Terminal");

  statusLabel = makeLabel(home.obj, "", &lv_font_montserrat_14, MUTED);
  lv_obj_align(statusLabel, LV_ALIGN_TOP_MID, 0, 38);

  lv_obj_t* card = makePanel(home.obj, 110, 64);
  lv_obj_t* icon = makeLabel(card, LV_SYMBOL_DOWNLOAD, &lv_font_montserrat_28, TEXT);
  lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 4);
  lv_obj_t* text = makeLabel(card, "Karte auflegen", &lv_font_montserrat_20, TEXT);
  lv_obj_align(text, LV_ALIGN_BOTTOM_MID, 0, -6);

  lv_obj_t* list = lv_list_create(home.obj);
  lv_obj_set_size(list, 220, 130);
  lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, -8);
  lv_obj_t* b;
  b = lv_list_add_btn(list, LV_SYMBOL_CALL, "Anrufen");
  lv_obj_add_event_cb(b, onHomeMenu, LV_EVENT_CLICKED, &contacts);
  b = lv_list_add_btn(list, LV_SYMBOL_WIFI, "Status");
  lv_obj_add_event_cb(b, onHomeMenu, LV_EVENT_CLICKED, &status);
  b = lv_list_add_btn(list, LV_SYMBOL_SETTINGS, "Einstellungen");
  lv_obj_add_event_cb(b, onHomeMenu, LV_EVENT_CLICKED, &settings);
}

void buildStatus() {
  status = makeScreen("Status");

  static const char* const keys[] = {"Terminal", "WLAN", "MQTT", "Reader"};
  lv_obj_t* panel = makePanel(status.obj, 190, 48);
  for (int i = 0; i < 4; i++) {
    lv_obj_t* k = makeLabel(panel, keys[i], &lv_font_montserrat_14, MUTED);
    lv_obj_align(k, LV_ALIGN_TOP_LEFT, 0, i * 42);
    infoValues[i] = makeLabel(panel, "-", &lv_font_montserrat_20, TEXT);
    // Zu lange Werte enden mit "..." statt über den Rand zu laufen
    lv_obj_set_width(infoValues[i], 190);
    lv_label_set_long_mode(infoValues[i], LV_LABEL_LONG_DOT);
    lv_obj_align(infoValues[i], LV_ALIGN_TOP_LEFT, 0, i * 42 + 16);
  }

  lv_obj_t* back = makeButton(status.obj, LV_SYMBOL_LEFT " Zurueck", goHome, PANEL);
  lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildSettings() {
  settings = makeScreen("Einstellungen");

  lv_obj_t* panel = makePanel(settings.obj, 110, 48);
  lv_obj_t* k = makeLabel(panel, "Helligkeit", &lv_font_montserrat_20, TEXT);
  lv_obj_align(k, LV_ALIGN_TOP_LEFT, 0, 0);
  brightnessValue = makeLabel(panel, "80 %", &lv_font_montserrat_20, TEXT);
  lv_obj_align(brightnessValue, LV_ALIGN_TOP_RIGHT, 0, 0);

  // Encoder: Regler auswählen, drücken = verstellen, nochmal drücken = fertig
  lv_obj_t* slider = lv_slider_create(panel);
  lv_obj_set_width(slider, 180);
  lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -10);
  lv_slider_set_range(slider, 1, 10);  // 10 % Schritte, nie ganz dunkel
  lv_slider_set_value(slider, 8, LV_ANIM_OFF);
  lv_obj_add_event_cb(slider, onBrightnessChanged, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_t* hint = makeLabel(settings.obj, "Regler waehlen, druecken,\ndrehen, druecken",
                             &lv_font_montserrat_14, MUTED);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 170);

  lv_obj_t* back = makeButton(settings.obj, LV_SYMBOL_LEFT " Zurueck", goHome, PANEL);
  lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildContacts() {
  contacts = makeScreen("Anrufen");

  lv_obj_t* list = lv_list_create(contacts.obj);
  lv_obj_set_size(list, 220, 266);
  lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, -8);

  lv_obj_t* back = lv_list_add_btn(list, LV_SYMBOL_LEFT, "Zurueck");
  lv_obj_add_event_cb(back, goHome, LV_EVENT_CLICKED, nullptr);
  for (const Contact& c : CONTACTS) {
    lv_obj_t* b = lv_list_add_btn(list, LV_SYMBOL_CALL, c.label);
    lv_obj_add_event_cb(b, onContact, LV_EVENT_CLICKED, const_cast<Contact*>(&c));
  }
  // Fokus auf den ersten Kontakt statt auf "Zurueck"
  lv_group_focus_obj(lv_obj_get_child(list, 1));
}

void buildCall() {
  call = makeScreen("Anruf");

  lv_obj_t* icon = makeLabel(call.obj, LV_SYMBOL_CALL, &lv_font_montserrat_28, TEXT);
  lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 70);
  callName = makeLabel(call.obj, "", &lv_font_montserrat_20, TEXT);
  lv_obj_set_width(callName, 220);
  lv_obj_set_style_text_align(callName, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(callName, LV_ALIGN_TOP_MID, 0, 120);
  lv_obj_t* state = makeLabel(call.obj, "Verbinde ...", &lv_font_montserrat_14, MUTED);
  lv_obj_align(state, LV_ALIGN_TOP_MID, 0, 155);

  lv_obj_t* hangup = makeButton(call.obj, LV_SYMBOL_CLOSE " Auflegen", onHangupClicked, DENY_RED);
  lv_obj_align(hangup, LV_ALIGN_BOTTOM_MID, 0, -10);
}

// Liegt auf der obersten Ebene und damit über jedem Bildschirm.
void buildOverlay() {
  overlay = lv_obj_create(lv_layer_top());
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
  encoder = findEncoder();

  // Reihenfolge egal: Verweise zwischen Bildschirmen gehen über Zeiger auf
  // die globalen Screen-Strukturen, nicht über deren Inhalt.
  buildHome();
  buildStatus();
  buildSettings();
  buildContacts();
  buildCall();
  buildOverlay();

  if (encoder) lv_indev_set_group(encoder, home.group);
  lv_scr_load(home.obj);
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

void setInfo(Info field, const char* value) {
  lv_label_set_text(infoValues[static_cast<int>(field)], value);
}

void onCall(CallHandler handler) { callHandler = handler; }
void onHangup(HangupHandler handler) { hangupHandler = handler; }
void onBrightness(BrightnessHandler handler) { brightnessHandler = handler; }

}  // namespace ui

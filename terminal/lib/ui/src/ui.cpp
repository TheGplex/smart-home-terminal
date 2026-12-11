#include "ui.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <lvgl.h>


namespace ui {

namespace {

constexpr uint32_t RESULT_SHOW_MS = 3000;
constexpr lv_coord_t SCREEN_W = 240;
constexpr lv_coord_t SCREEN_H = 320;
constexpr uint32_t SCREEN_ANIM_MS = 150;
constexpr size_t MAX_PEOPLE = 32;
constexpr intptr_t BACK_ID = -1;  // ID of the "Back" entry in lists
constexpr intptr_t NONE_ID = 0;   // nothing focused (employee IDs are > 0)

// ---------- colors ----------

const lv_color_t BG = lv_color_hex(0x101418);
const lv_color_t PANEL = lv_color_hex(0x1E2A36);
const lv_color_t TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t MUTED = lv_color_hex(0x8A97A3);
const lv_color_t OK_GREEN = lv_color_hex(0x1E8E3E);
const lv_color_t DENY_RED = lv_color_hex(0xC5221F);
const lv_color_t WARN_GREY = lv_color_hex(0x5F6368);
const lv_color_t ONLINE = lv_color_hex(0x1E8E3E);
const lv_color_t OFFLINE = lv_color_hex(0x9AA0A6);

// ---------- data ----------

struct StoredPerson {
  int id;
  char name[24];
  bool online;
  bool here;
  char place[24];
};

StoredPerson people[MAX_PEOPLE];
size_t peopleCount = 0;
int selectedId = 0;  // person on the person, call and voice message screens

CallHandler callHandler = nullptr;
HangupHandler hangupHandler = nullptr;
VoiceHandler voiceHandler = nullptr;
LogoutHandler logoutHandler = nullptr;
BrightnessHandler brightnessHandler = nullptr;

const StoredPerson* findPerson(int id) {
  for (size_t i = 0; i < peopleCount; i++) {
    if (people[i].id == id) return &people[i];
  }
  return nullptr;
}

// ---------- screens ----------

// Every screen has its own encoder group, so focus never jumps to
// controls of a screen that is not visible.
struct Screen {
  lv_obj_t* obj = nullptr;
  lv_group_t* group = nullptr;
};

Screen home, contacts, person, call, voice, logoutScr, status, settings;
lv_indev_t* encoder = nullptr;

// home
lv_obj_t* statusLabel;
lv_obj_t* hereLabel;
// contacts, logout
lv_obj_t* contactList;
lv_obj_t* logoutList;
// person
lv_obj_t* personName;
lv_obj_t* personState;
lv_obj_t* personButtons;
// call, voice message
lv_obj_t* callName;
lv_obj_t* voiceName;
// status, settings
lv_obj_t* infoValues[4];
lv_obj_t* brightnessValue;
// result overlay
lv_obj_t* overlay;
lv_obj_t* overlayIcon;
lv_obj_t* overlayTitle;
lv_obj_t* overlayText;
lv_timer_t* hideTimer;

lv_indev_t* findEncoder() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) {
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_ENCODER) return i;
  }
  return nullptr;
}

bool isActive(const Screen& s) { return lv_scr_act() == s.obj; }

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

// Single line with fixed width; long texts end with "...". LONG_DOT only
// truncates with a limited height, otherwise LVGL wraps.
void makeSingleLine(lv_obj_t* label, lv_coord_t width) {
  lv_obj_set_width(label, width);
  lv_obj_set_height(label, lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)));
  lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
}

// Empty screen with a title. All controls created afterwards go into its
// encoder group. Returns the title in case it needs to change.
lv_obj_t* makeScreen(Screen& s, const char* title) {
  s.group = lv_group_create();
  lv_group_set_default(s.group);
  s.obj = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(s.obj, BG, 0);
  lv_obj_clear_flag(s.obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* t = makeLabel(s.obj, title, &lv_font_montserrat_20, TEXT);
  makeSingleLine(t, 230);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 10);
  return t;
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

lv_obj_t* makeList(lv_obj_t* parent, lv_coord_t h) {
  lv_obj_t* list = lv_list_create(parent);
  lv_obj_set_size(list, 220, h);
  lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, -6);
  return list;
}

// List entry with an ID in user_data. Long texts scroll.
lv_obj_t* addListButton(lv_obj_t* list, const char* icon, const char* text, intptr_t id,
                        lv_event_cb_t cb) {
  lv_obj_t* b = lv_list_add_btn(list, icon, text);
  lv_obj_set_user_data(b, reinterpret_cast<void*>(id));
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(id));
  return b;
}

intptr_t eventId(lv_event_t* e) {
  return reinterpret_cast<intptr_t>(lv_event_get_user_data(e));
}

// Restore focus to the same entry after a list has been rebuilt.
intptr_t focusedId(lv_group_t* g) {
  lv_obj_t* f = lv_group_get_focused(g);
  return f ? reinterpret_cast<intptr_t>(lv_obj_get_user_data(f)) : NONE_ID;
}

// Looks for the entry with this ID. If it no longer exists (or nothing was
// focused), the first entry after "Back" gets the focus.
void refocus(lv_obj_t* list, intptr_t id) {
  lv_obj_t* first = nullptr;
  uint32_t n = lv_obj_get_child_cnt(list);
  for (uint32_t i = 0; i < n; i++) {
    lv_obj_t* c = lv_obj_get_child(list, i);
    if (lv_obj_get_group(c) == nullptr) continue;  // plain text row
    intptr_t cid = reinterpret_cast<intptr_t>(lv_obj_get_user_data(c));
    if (id != NONE_ID && cid == id) {
      lv_group_focus_obj(c);
      return;
    }
    if (first == nullptr && cid != BACK_ID) first = c;
  }
  if (first) lv_group_focus_obj(first);
}

// ---------- events ----------

void goHome(lv_event_t*) { show(home, true); }
void goContacts(lv_event_t*) { show(contacts, true); }

void onHomeMenu(lv_event_t* e) {
  Screen* target = static_cast<Screen*>(lv_event_get_user_data(e));
  // Freshly opened lists start at the first entry, not at "Back".
  if (target == &contacts) refocus(contactList, NONE_ID);
  if (target == &logoutScr) refocus(logoutList, NONE_ID);
  show(*target);
}

void refreshPerson();

void onContactClicked(lv_event_t* e) {
  intptr_t id = eventId(e);
  if (id == BACK_ID) {
    show(home, true);
    return;
  }
  selectedId = static_cast<int>(id);
  refreshPerson();
  show(person);
}

void onCallClicked(lv_event_t*) {
  const StoredPerson* p = findPerson(selectedId);
  lv_label_set_text(callName, p ? p->name : "");
  show(call);
  if (callHandler) callHandler(selectedId);
}

void onHangupClicked(lv_event_t*) {
  if (hangupHandler) hangupHandler();
  show(person, true);
}

void onVoiceClicked(lv_event_t*) {
  const StoredPerson* p = findPerson(selectedId);
  lv_label_set_text(voiceName, p ? p->name : "");
  show(voice);
  if (voiceHandler) voiceHandler(selectedId, VoiceAction::Start);
}

void onVoiceSend(lv_event_t*) {
  if (voiceHandler) voiceHandler(selectedId, VoiceAction::Send);
  const StoredPerson* p = findPerson(selectedId);
  show(contacts, true);
  showResult(Result::MessageSent, p ? p->name : nullptr);
}

void onVoiceCancel(lv_event_t*) {
  if (voiceHandler) voiceHandler(selectedId, VoiceAction::Cancel);
  show(person, true);
}

void onLogoutClicked(lv_event_t* e) {
  intptr_t id = eventId(e);
  if (id == BACK_ID) {
    show(home, true);
    return;
  }
  // The firmware reports the result (goodbye) via showResult() once the Pi
  // has confirmed.
  if (logoutHandler) logoutHandler(static_cast<int>(id));
  show(home, true);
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

// ---------- content from the presence list ----------

void refreshHome() {
  char buf[96] = "";
  size_t len = 0;
  for (size_t i = 0; i < peopleCount; i++) {
    if (!people[i].here) continue;
    len += snprintf(buf + len, sizeof(buf) - len, "%s%s", len ? ", " : "", people[i].name);
    if (len >= sizeof(buf)) break;
  }
  if (len == 0) {
    lv_label_set_text(hereLabel, "Nobody logged in");
  } else {
    lv_label_set_text_fmt(hereLabel, "Here: %s", buf);
  }
}

void refreshContacts() {
  intptr_t keep = focusedId(contacts.group);
  lv_group_set_default(contacts.group);
  lv_obj_clean(contactList);

  addListButton(contactList, LV_SYMBOL_LEFT, "Back", BACK_ID, onContactClicked);
  for (size_t i = 0; i < peopleCount; i++) {
    const StoredPerson& p = people[i];
    if (p.here) continue;  // people here are not called
    lv_obj_t* b = addListButton(contactList, p.online ? LV_SYMBOL_CALL : LV_SYMBOL_ENVELOPE,
                                p.name, p.id, onContactClicked);
    lv_obj_t* icon = lv_obj_get_child(b, 0);
    lv_obj_set_style_text_color(icon, p.online ? ONLINE : OFFLINE, 0);
  }
  refocus(contactList, keep);
}

void refreshLogout() {
  intptr_t keep = focusedId(logoutScr.group);
  lv_group_set_default(logoutScr.group);
  lv_obj_clean(logoutList);

  addListButton(logoutList, LV_SYMBOL_LEFT, "Back", BACK_ID, onLogoutClicked);
  size_t here = 0;
  for (size_t i = 0; i < peopleCount; i++) {
    if (!people[i].here) continue;
    addListButton(logoutList, LV_SYMBOL_POWER, people[i].name, people[i].id, onLogoutClicked);
    here++;
  }
  if (here == 0) lv_list_add_text(logoutList, "Nobody logged in");
  refocus(logoutList, keep);
}

// Person screen: status and buttons depending on online/offline.
void refreshPerson() {
  const StoredPerson* p = findPerson(selectedId);
  if (p == nullptr) return;

  lv_label_set_text(personName, p->name);
  if (p->online) {
    lv_label_set_text_fmt(personState, LV_SYMBOL_CALL " logged in: %s", p->place);
    lv_obj_set_style_text_color(personState, ONLINE, 0);
  } else {
    lv_label_set_text(personState, LV_SYMBOL_ENVELOPE " offline");
    lv_obj_set_style_text_color(personState, OFFLINE, 0);
  }

  // Rebuild the buttons so the encoder order is correct.
  lv_group_set_default(person.group);
  lv_obj_clean(personButtons);
  if (p->online) makeButton(personButtons, LV_SYMBOL_CALL " Call", onCallClicked, OK_GREEN);
  makeButton(personButtons, LV_SYMBOL_AUDIO " Voice message", onVoiceClicked, PANEL);
  makeButton(personButtons, LV_SYMBOL_LEFT " Back", goContacts, PANEL);
}

// ---------- construction ----------

void buildHome() {
  makeScreen(home, "Smart Home Terminal");

  statusLabel = makeLabel(home.obj, "", &lv_font_montserrat_14, MUTED);
  lv_obj_align(statusLabel, LV_ALIGN_TOP_MID, 0, 36);

  lv_obj_t* card = makePanel(home.obj, 98, 58);
  lv_obj_t* icon = makeLabel(card, LV_SYMBOL_DOWNLOAD, &lv_font_montserrat_20, TEXT);
  lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, -4);
  lv_obj_t* text = makeLabel(card, "Present card", &lv_font_montserrat_20, TEXT);
  lv_obj_align(text, LV_ALIGN_CENTER, 0, 2);
  hereLabel = makeLabel(card, "", &lv_font_montserrat_14, MUTED);
  makeSingleLine(hereLabel, 196);
  lv_obj_set_style_text_align(hereLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(hereLabel, LV_ALIGN_BOTTOM_MID, 0, 4);

  lv_obj_t* list = makeList(home.obj, 156);
  struct Entry {
    const char* icon;
    const char* text;
    Screen* target;
  };
  static const Entry entries[] = {
      {LV_SYMBOL_CALL, "Contacts", &contacts},
      {LV_SYMBOL_POWER, "Log out", &logoutScr},
      {LV_SYMBOL_WIFI, "Status", &status},
      {LV_SYMBOL_SETTINGS, "Settings", &settings},
  };
  for (const Entry& en : entries) {
    lv_obj_t* b = lv_list_add_btn(list, en.icon, en.text);
    lv_obj_add_event_cb(b, onHomeMenu, LV_EVENT_CLICKED, en.target);
  }
}

void buildContacts() {
  makeScreen(contacts, "Contacts");
  contactList = makeList(contacts.obj, 266);
}

void buildPerson() {
  personName = makeScreen(person, "");
  personState = makeLabel(person.obj, "", &lv_font_montserrat_14, MUTED);
  lv_obj_align(personState, LV_ALIGN_TOP_MID, 0, 40);

  // container for the buttons, stacked from the bottom
  personButtons = lv_obj_create(person.obj);
  lv_obj_remove_style_all(personButtons);
  lv_obj_set_size(personButtons, 220, 170);
  lv_obj_align(personButtons, LV_ALIGN_BOTTOM_MID, 0, -6);
  lv_obj_set_flex_flow(personButtons, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(personButtons, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(personButtons, 10, 0);
}

void buildCall() {
  makeScreen(call, "Call");
  lv_obj_t* icon = makeLabel(call.obj, LV_SYMBOL_CALL, &lv_font_montserrat_28, TEXT);
  lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 70);
  callName = makeLabel(call.obj, "", &lv_font_montserrat_20, TEXT);
  lv_obj_set_width(callName, 220);
  lv_obj_set_style_text_align(callName, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(callName, LV_ALIGN_TOP_MID, 0, 120);
  lv_obj_t* state = makeLabel(call.obj, "Connecting ...", &lv_font_montserrat_14, MUTED);
  lv_obj_align(state, LV_ALIGN_TOP_MID, 0, 155);
  lv_obj_t* hangup = makeButton(call.obj, LV_SYMBOL_CLOSE " Hang up", onHangupClicked, DENY_RED);
  lv_obj_align(hangup, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildVoice() {
  makeScreen(voice, "Voice message");
  lv_obj_t* icon = makeLabel(voice.obj, LV_SYMBOL_AUDIO, &lv_font_montserrat_28, DENY_RED);
  lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 56);
  lv_obj_t* to = makeLabel(voice.obj, "to", &lv_font_montserrat_14, MUTED);
  lv_obj_align(to, LV_ALIGN_TOP_MID, 0, 98);
  voiceName = makeLabel(voice.obj, "", &lv_font_montserrat_20, TEXT);
  lv_obj_set_width(voiceName, 220);
  lv_obj_set_style_text_align(voiceName, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(voiceName, LV_ALIGN_TOP_MID, 0, 116);
  lv_obj_t* state = makeLabel(voice.obj, "Recording ...", &lv_font_montserrat_14, MUTED);
  lv_obj_align(state, LV_ALIGN_TOP_MID, 0, 146);

  lv_obj_t* send = makeButton(voice.obj, LV_SYMBOL_OK " Send", onVoiceSend, OK_GREEN);
  lv_obj_align(send, LV_ALIGN_BOTTOM_MID, 0, -64);
  lv_obj_t* cancel = makeButton(voice.obj, LV_SYMBOL_CLOSE " Cancel", onVoiceCancel, PANEL);
  lv_obj_align(cancel, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildLogout() {
  makeScreen(logoutScr, "Log out");
  logoutList = makeList(logoutScr.obj, 266);
}

void buildStatus() {
  makeScreen(status, "Status");
  static const char* const keys[] = {"Terminal", "WLAN", "MQTT", "Reader"};
  lv_obj_t* panel = makePanel(status.obj, 190, 48);
  for (int i = 0; i < 4; i++) {
    lv_obj_t* k = makeLabel(panel, keys[i], &lv_font_montserrat_14, MUTED);
    lv_obj_align(k, LV_ALIGN_TOP_LEFT, 0, i * 42);
    infoValues[i] = makeLabel(panel, "-", &lv_font_montserrat_20, TEXT);
    // Long values end with "..." instead of running over the edge
    makeSingleLine(infoValues[i], 190);
    lv_obj_align(infoValues[i], LV_ALIGN_TOP_LEFT, 0, i * 42 + 16);
  }
  lv_obj_t* back = makeButton(status.obj, LV_SYMBOL_LEFT " Back", goHome, PANEL);
  lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -10);
}

void buildSettings() {
  makeScreen(settings, "Settings");
  lv_obj_t* panel = makePanel(settings.obj, 110, 48);
  lv_obj_t* k = makeLabel(panel, "Brightness", &lv_font_montserrat_20, TEXT);
  lv_obj_align(k, LV_ALIGN_TOP_LEFT, 0, 0);
  brightnessValue = makeLabel(panel, "80 %", &lv_font_montserrat_20, TEXT);
  lv_obj_align(brightnessValue, LV_ALIGN_TOP_RIGHT, 0, 0);

  // Encoder: select the slider, press = adjust, press again = done
  lv_obj_t* slider = lv_slider_create(panel);
  lv_obj_set_width(slider, 180);
  lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -10);
  lv_slider_set_range(slider, 1, 10);  // 10 % steps, never completely dark
  lv_slider_set_value(slider, 8, LV_ANIM_OFF);
  lv_obj_add_event_cb(slider, onBrightnessChanged, LV_EVENT_VALUE_CHANGED, nullptr);

  lv_obj_t* hint = makeLabel(settings.obj, "Select slider, press,\nturn, press",
                             &lv_font_montserrat_14, MUTED);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 170);

  lv_obj_t* back = makeButton(settings.obj, LV_SYMBOL_LEFT " Back", goHome, PANEL);
  lv_obj_align(back, LV_ALIGN_BOTTOM_MID, 0, -10);
}

// Lives on the top layer, i.e. above every screen.
void buildOverlay() {
  overlay = lv_obj_create(lv_layer_top());
  lv_obj_set_size(overlay, SCREEN_W, SCREEN_H);
  lv_obj_center(overlay);
  lv_obj_set_style_radius(overlay, 0, 0);
  lv_obj_set_style_border_width(overlay, 0, 0);
  lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);

  overlayIcon = makeLabel(overlay, "", &lv_font_montserrat_28, TEXT);
  lv_obj_align(overlayIcon, LV_ALIGN_CENTER, 0, -60);
  overlayTitle = makeLabel(overlay, "", &lv_font_montserrat_28, TEXT);
  makeSingleLine(overlayTitle, SCREEN_W - 10);
  lv_obj_set_style_text_align(overlayTitle, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(overlayTitle, LV_ALIGN_CENTER, 0, -10);
  overlayText = makeLabel(overlay, "", &lv_font_montserrat_20, TEXT);
  lv_obj_set_width(overlayText, SCREEN_W - 20);
  lv_obj_set_style_text_align(overlayText, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(overlayText, LV_ALIGN_CENTER, 0, 40);

  hideTimer = lv_timer_create(hideOverlay, RESULT_SHOW_MS, nullptr);
  lv_timer_pause(hideTimer);
}

}  // namespace

void begin() {
  encoder = findEncoder();

  // Order does not matter: references between screens use pointers to the
  // global screen structs, not their contents.
  buildHome();
  buildContacts();
  buildPerson();
  buildCall();
  buildVoice();
  buildLogout();
  buildStatus();
  buildSettings();
  buildOverlay();
  setPeople(nullptr, 0);

  if (encoder) lv_indev_set_group(encoder, home.group);
  lv_scr_load(home.obj);
}

void showResult(Result result, const char* name) {
  lv_color_t color = WARN_GREY;
  const char* icon = LV_SYMBOL_WARNING;
  const char* title = "";
  const char* text = name ? name : "";

  switch (result) {
    case Result::Granted:
      color = OK_GREEN;
      icon = LV_SYMBOL_OK;
      title = "Welcome";
      break;
    case Result::LoggedOut:
      color = PANEL;
      icon = LV_SYMBOL_POWER;
      title = "Goodbye";
      break;
    case Result::Enrolled:
      color = OK_GREEN;
      icon = LV_SYMBOL_PLUS;
      title = "Enrolled";
      break;
    case Result::Denied:
      color = DENY_RED;
      icon = LV_SYMBOL_CLOSE;
      title = "Denied";
      text = "Card not authorized";
      break;
    case Result::Offline:
      color = WARN_GREY;
      icon = LV_SYMBOL_WARNING;
      title = "Denied";
      text = "No connection to the server";
      break;
    case Result::MessageSent:
      color = OK_GREEN;
      icon = LV_SYMBOL_AUDIO;
      title = "Sent";
      break;
    case Result::Failed:
      color = WARN_GREY;
      icon = LV_SYMBOL_WARNING;
      title = "Failed";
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

void setPeople(const Person* list, size_t count) {
  peopleCount = count < MAX_PEOPLE ? count : MAX_PEOPLE;
  for (size_t i = 0; i < peopleCount; i++) {
    StoredPerson& p = people[i];
    p.id = list[i].id;
    snprintf(p.name, sizeof(p.name), "%s", list[i].name ? list[i].name : "?");
    snprintf(p.place, sizeof(p.place), "%s", list[i].place ? list[i].place : "");
    p.online = list[i].online;
    p.here = list[i].here;
  }

  lv_group_t* previous = lv_group_get_default();
  refreshHome();
  refreshContacts();
  refreshLogout();
  if (isActive(person) || isActive(voice) || isActive(call)) refreshPerson();
  lv_group_set_default(previous);
}

void back() {
  if (!lv_obj_has_flag(overlay, LV_OBJ_FLAG_HIDDEN)) {
    hideOverlay(nullptr);
  } else if (isActive(call)) {
    onHangupClicked(nullptr);
  } else if (isActive(voice)) {
    onVoiceCancel(nullptr);
  } else if (isActive(person)) {
    show(contacts, true);
  } else if (!isActive(home)) {
    show(home, true);
  }
}

void callKey() {
  if (isActive(call)) {
    onHangupClicked(nullptr);
    return;
  }
  const StoredPerson* p = findPerson(selectedId);
  if (isActive(person) && p && p->online) onCallClicked(nullptr);
}

void onCall(CallHandler handler) { callHandler = handler; }
void onHangup(HangupHandler handler) { hangupHandler = handler; }
void onVoice(VoiceHandler handler) { voiceHandler = handler; }
void onLogout(LogoutHandler handler) { logoutHandler = handler; }
void onBrightness(BrightnessHandler handler) { brightnessHandler = handler; }

}  // namespace ui

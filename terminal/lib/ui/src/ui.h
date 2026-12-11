#pragma once

#include <stddef.h>
#include <stdint.h>

// Screens of the terminal. The rest of the firmware (RFID, network, later SIP)
// reports state through these functions and receives user actions through
// the handlers.
namespace ui {

enum class Result { Granted, LoggedOut, Enrolled, Denied, Offline, MessageSent, Failed };
enum class Info { Terminal, Wlan, Mqtt, Reader };
enum class VoiceAction { Start, Send, Cancel };

// A person from the Pi's presence list.
struct Person {
  int id;
  const char* name;
  bool online;
  bool here;          // logged in at this terminal
  const char* place;  // terminal name, only when online
};

using CallHandler = void (*)(int employeeId);
using HangupHandler = void (*)();
using VoiceHandler = void (*)(int employeeId, VoiceAction action);
using LogoutHandler = void (*)(int employeeId);
using BrightnessHandler = void (*)(uint8_t percent);

void begin();

// Shows a result for 3 s on top of any screen.
// name: person for Granted/LoggedOut/Enrolled, recipient for MessageSent,
// short message for Failed.
void showResult(Result result, const char* name = nullptr);

// Status line on the home screen, e.g. "terminal1 | connected".
void setStatus(const char* text);

// Values on the status screen.
void setInfo(Info field, const char* value);

// Presence list. The strings are copied. Updates the home screen,
// contacts, person screen and logout screen.
void setPeople(const Person* people, size_t count);

// Hardware buttons (ESP32-S3 terminal).
// Back: one level up; hangs up a call, cancels a voice message, closes a result.
void back();
// Call: calls the person on the person screen (if online), hangs up during a call.
void callKey();

void onCall(CallHandler handler);
void onHangup(HangupHandler handler);
void onVoice(VoiceHandler handler);
void onLogout(LogoutHandler handler);
void onBrightness(BrightnessHandler handler);

}  // namespace ui

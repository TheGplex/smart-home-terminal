#pragma once

#include <stddef.h>
#include <stdint.h>

// Bildschirme des Terminals. Die übrige Firmware (RFID, Netz, später SIP)
// meldet Zustände über diese Funktionen und bekommt Bedienaktionen über
// die Handler zurück.
//
// Hinweis: Die eingebauten LVGL-Schriften enthalten keine Umlaute.
// Texte deshalb vorerst ohne ä/ö/ü, eigene Schrift folgt.
namespace ui {

enum class Result { Granted, LoggedOut, Enrolled, Denied, Offline, MessageSent };
enum class Info { Terminal, Wlan, Mqtt, Reader };
enum class VoiceAction { Start, Send, Cancel };

// Eine Person aus der Anwesenheitsliste des Pi.
struct Person {
  int id;
  const char* name;
  bool online;
  bool here;          // an diesem Terminal angemeldet
  const char* place;  // Name des Terminals, nur wenn online
};

using CallHandler = void (*)(int employeeId);
using HangupHandler = void (*)();
using VoiceHandler = void (*)(int employeeId, VoiceAction action);
using LogoutHandler = void (*)(int employeeId);
using BrightnessHandler = void (*)(uint8_t percent);

void begin();

// Zeigt ein Ergebnis 3 s lang über jedem Bildschirm.
// name: Person bei Granted/LoggedOut/Enrolled, Empfänger bei MessageSent.
void showResult(Result result, const char* name = nullptr);

// Statuszeile auf der Startseite, z. B. "terminal1 | verbunden".
void setStatus(const char* text);

// Werte auf der Status-Seite.
void setInfo(Info field, const char* value);

// Anwesenheitsliste. Die Texte werden kopiert. Aktualisiert Startseite,
// Kontakte, Personenseite und Abmelden.
void setPeople(const Person* people, size_t count);

void onCall(CallHandler handler);
void onHangup(HangupHandler handler);
void onVoice(VoiceHandler handler);
void onLogout(LogoutHandler handler);
void onBrightness(BrightnessHandler handler);

}  // namespace ui

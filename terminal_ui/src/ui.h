#pragma once

#include <stdint.h>

// Bildschirme des Terminals. Die übrige Firmware (RFID, Netz, später SIP)
// meldet Zustände über diese Funktionen und bekommt Bedienaktionen über
// die Handler zurück.
//
// Hinweis: Die eingebauten LVGL-Schriften enthalten keine Umlaute.
// Texte deshalb vorerst ohne ä/ö/ü, eigene Schrift folgt.
namespace ui {

enum class Result { Granted, Enrolled, Denied, Offline };
enum class Info { Terminal, Wlan, Mqtt, Reader };

using CallHandler = void (*)(const char* target);  // target = Terminal-ID
using HangupHandler = void (*)();
using BrightnessHandler = void (*)(uint8_t percent);

void begin();

// Zeigt das Ergebnis einer Kartenprüfung 3 s lang über jedem Bildschirm.
// name nur bei Granted/Enrolled.
void showResult(Result result, const char* name = nullptr);

// Statuszeile auf der Startseite, z. B. "terminal1 | verbunden".
void setStatus(const char* text);

// Werte auf der Status-Seite.
void setInfo(Info field, const char* value);

void onCall(CallHandler handler);
void onHangup(HangupHandler handler);
void onBrightness(BrightnessHandler handler);

}  // namespace ui

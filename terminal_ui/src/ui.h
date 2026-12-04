#pragma once

// Bildschirme des Terminals. Später ruft die RFID-Logik aus NFC_DB
// showResult() auf, statt das Ergebnis auf die Konsole zu schreiben.
//
// Hinweis: Die eingebauten LVGL-Schriften enthalten keine Umlaute.
// Texte deshalb vorerst ohne ä/ö/ü, eigene Schrift folgt.
namespace ui {

enum class Result { Granted, Enrolled, Denied, Offline };

void begin();

// Zeigt das Ergebnis einer Kartenprüfung 3 s lang als Vollbild.
// name nur bei Granted/Enrolled.
void showResult(Result result, const char* name = nullptr);

// Statuszeile unter dem Titel, z. B. "terminal1 | verbunden".
void setStatus(const char* text);

}  // namespace ui

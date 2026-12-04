#pragma once

#include <Arduino.h>

#include "card_reader.h"

// Lokale Nutzerdatenbank auf LittleFS.
//
// Gespeichert wird nie die UID selbst, sondern SHA-256(Salt || UID).
// Der Salt wird beim ersten Start zufällig erzeugt und bleibt auf dem Gerät.
//
// verify() ist die einzige Stelle, die später durch eine MQTT-Anfrage an
// den Raspberry Pi ersetzt wird. Der Rest der Firmware bleibt dabei gleich.
namespace user_db {

struct User {
  String name;
  String role;
};

enum class EnrollResult { Ok, AlreadyEnrolled, NameTaken, StorageError };

// Mountet LittleFS (formatiert beim ersten Start) und lädt/erzeugt den Salt.
bool begin();

// Prüft eine Karte. Bei Treffer wird user befüllt.
bool verify(const card_reader::Uid& uid, User& user);

EnrollResult enroll(const card_reader::Uid& uid, const String& name, const String& role);

bool remove(const String& name);

// Ruft fn für jeden Nutzer auf und gibt die Anzahl zurück.
size_t forEach(void (*fn)(const User&));

// Löscht alle Nutzer. Der Salt bleibt erhalten.
void wipe();

}  // namespace user_db

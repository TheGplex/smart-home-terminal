#pragma once

#include <Arduino.h>

#include "card_reader.h"

// Prüft Karten über den RFID-Dienst auf dem Raspberry Pi.
// Protokoll: pi_server/docs/protocol.md
namespace remote_auth {

enum class Status {
  Granted,   // Zutritt erlaubt
  Enrolled,  // Karte wurde angelernt (vom Pi vorgemerkt)
  Denied,    // Karte unbekannt oder gesperrt
  Error,     // Pi hat die Anfrage abgelehnt
  Timeout,   // keine Antwort innerhalb von 3 s
  Offline,   // keine MQTT-Verbindung
};

struct Result {
  Status status;
  String name;
  String role;
  String reason;
  String session;  // bei Granted: "login" oder "logout"
};

// Verarbeitet Antworten auf sht/terminal/<id>/rfid/response.
void onMessage(const char* topic, const uint8_t* payload, unsigned int len);

// Schickt die UID an den Pi und wartet höchstens 3 s auf die Antwort.
// Ohne Antwort gilt die Karte als abgelehnt.
Result check(const card_reader::Uid& uid);

}  // namespace remote_auth

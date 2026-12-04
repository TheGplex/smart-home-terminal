#pragma once

#include <Arduino.h>

// Anwesenheit aller Mitarbeiter (vom Pi auf sht/presence) und Abmelden über
// das Terminal. Protokoll: pi_server/docs/protocol.md
namespace presence {

constexpr size_t MAX_PEOPLE = 32;

struct Person {
  int id;
  String name;
  bool online;
  String terminal;  // nur wenn online
  String place;     // Name des Terminals, nur wenn online
};

// Verarbeitet sht/presence und sht/terminal/<id>/session/response.
void onPresence(const uint8_t* payload, unsigned int len);
void onSessionResponse(const uint8_t* payload, unsigned int len);

size_t count();
const Person& at(size_t i);
bool received();  // schon eine Liste vom Pi bekommen?

// Meldet eine Person ab, die an diesem Terminal angemeldet ist. Wartet
// höchstens 3 s auf die Bestätigung. reason bekommt bei false den Grund.
bool logout(int employeeId, String& reason);

}  // namespace presence

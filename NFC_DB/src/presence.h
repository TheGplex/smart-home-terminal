#pragma once

#include <Arduino.h>

// Presence of all employees (from the Pi on sht/presence) and logout via the
// terminal. Protocol: pi_server/docs/protocol.md
namespace presence {

constexpr size_t MAX_PEOPLE = 32;

struct Person {
  int id;
  String name;
  bool online;
  String terminal;  // only when online
  String place;     // terminal name, only when online
};

// Handles sht/presence and sht/terminal/<id>/session/response.
void onPresence(const uint8_t* payload, unsigned int len);
void onSessionResponse(const uint8_t* payload, unsigned int len);

size_t count();
const Person& at(size_t i);
bool received();  // already got a list from the Pi?

// Logs out a person who is logged in at this terminal. Waits at most 3 s
// for the confirmation. On false, reason receives the cause.
bool logout(int employeeId, String& reason);

}  // namespace presence

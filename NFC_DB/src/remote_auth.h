#pragma once

#include <Arduino.h>

#include "card_reader.h"

// Checks cards with the RFID service on the Raspberry Pi.
// Protokoll: pi_server/docs/protocol.md
namespace remote_auth {

enum class Status {
  Granted,   // access granted
  Enrolled,  // card was enrolled (pending on the Pi)
  Denied,    // card unknown or blocked
  Error,     // the Pi rejected the request
  Timeout,   // no response within 3 s
  Offline,   // no MQTT connection
};

struct Result {
  Status status;
  String name;
  String role;
  String reason;
  String session;  // with Granted: "login" or "logout"
};

// Handles responses on sht/terminal/<id>/rfid/response.
void onMessage(const char* topic, const uint8_t* payload, unsigned int len);

// Sends the UID to the Pi and waits at most 3 s for the response.
// Without a response the card counts as denied.
Result check(const card_reader::Uid& uid);

}  // namespace remote_auth

// NFC_DB: RFID access control for the Smart Home Terminal.
//
// Flow: present card -> read UID -> request to the Pi via MQTT
//       -> logged in / logged out / denied / enrolled.
// Presenting the same card again logs the person out.
// Employees and cards are managed on the Pi with sht-admin.
// Diagnostics via the serial console (115200 baud), see printHelp().

#include <Arduino.h>

#include "card_reader.h"
#include "net.h"
#include "presence.h"
#include "remote_auth.h"

namespace {

// The RC522 occasionally hangs. It is therefore checked regularly and also
// re-initialized as a precaution.
constexpr unsigned long READER_CHECK_MS = 2000;
constexpr unsigned long READER_REINIT_MS = 60000;
unsigned long lastReaderCheck = 0;
unsigned long lastReaderReinit = 0;

void watchReader() {
  unsigned long now = millis();
  if (now - lastReaderCheck < READER_CHECK_MS) return;
  lastReaderCheck = now;

  if (!card_reader::healthy()) {
    Serial.printf("RC522 not responding (0x%02X), restarting ...\n", card_reader::version());
    card_reader::reinit();
    lastReaderReinit = now;
    Serial.println(card_reader::healthy() ? "RC522 ready again." : "RC522 still dead, check the wiring.");
  } else if (now - lastReaderReinit > READER_REINIT_MS) {
    // The chip can hang and still report a valid version.
    card_reader::reinit();
    lastReaderReinit = now;
  }
}

// Dispatches incoming MQTT messages to the responsible module.
void onMessage(const char* topic, const uint8_t* payload, unsigned int len) {
  String t = topic;
  if (t == "sht/presence") {
    presence::onPresence(payload, len);
  } else if (t.endsWith("/rfid/response")) {
    remote_auth::onMessage(topic, payload, len);
  } else if (t.endsWith("/session/response")) {
    presence::onSessionResponse(payload, len);
  }
}

void printPresence() {
  if (!presence::received()) {
    Serial.println("No presence list from the Pi yet.");
    return;
  }
  for (size_t i = 0; i < presence::count(); i++) {
    const presence::Person& p = presence::at(i);
    if (p.online) {
      bool here = p.terminal == net::terminalId();
      Serial.printf("  %3d  %-20s logged in: %s%s\n", p.id, p.name.c_str(), p.place.c_str(),
                    here ? " (here)" : "");
    } else {
      Serial.printf("  %3d  %-20s offline\n", p.id, p.name.c_str());
    }
  }
}

void printHelp() {
  Serial.println("Commands:");
  Serial.println("  status       show WLAN, MQTT and reader");
  Serial.println("  presence     who is logged in where");
  Serial.println("  logout ID    log a person out at this terminal");
  Serial.println("  reader       check and restart the RC522");
  Serial.println("  help         this help");
  Serial.println("Users and cards are managed on the Pi (sht-admin).");
}

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;

  if (line == "status") {
    net::printStatus();
    Serial.printf("Reader:   Version 0x%02X (%s)\n", card_reader::version(),
                  card_reader::healthy() ? "ok" : "no response");
  } else if (line == "presence") {
    printPresence();
  } else if (line.startsWith("logout")) {
    int id = line.substring(6).toInt();
    if (id <= 0) {
      Serial.println("Usage: logout ID (see 'presence' for the ID)");
      return;
    }
    String reason;
    if (presence::logout(id, reason)) {
      Serial.println("Logged out.");
    } else {
      Serial.printf("Not logged out: %s\n", reason.c_str());
    }
  } else if (line == "reader") {
    Serial.printf("RC522 version before: 0x%02X\n", card_reader::version());
    card_reader::reinit();
    Serial.printf("RC522 version after restart: 0x%02X (%s)\n", card_reader::version(),
                  card_reader::healthy() ? "ok" : "no response");
  } else {
    printHelp();
  }
}

void showResult(const remote_auth::Result& r) {
  using remote_auth::Status;
  switch (r.status) {
    case Status::Granted:
      if (r.session == "logout") {
        Serial.printf("LOGGED OUT: Goodbye, %s\n", r.name.c_str());
      } else {
        Serial.printf("LOGGED IN: Welcome, %s (%s)\n", r.name.c_str(), r.role.c_str());
      }
      break;
    case Status::Enrolled:
      Serial.printf("ENROLLED: card now belongs to %s (%s)\n", r.name.c_str(), r.role.c_str());
      break;
    case Status::Denied:
      // The reason is for debugging only. The display will only show "denied".
      Serial.printf("DENIED (%s)\n", r.reason.c_str());
      break;
    case Status::Error:
      Serial.printf("ERROR from the Pi: %s\n", r.reason.c_str());
      break;
    case Status::Timeout:
      Serial.println("DENIED: no response from the Pi");
      break;
    case Status::Offline:
      Serial.println("DENIED: no connection to the Pi");
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nNFC_DB Terminal");

  if (!card_reader::begin()) {
    Serial.printf("RC522 not responding (version 0x%02X), check the wiring.\n",
                  card_reader::version());
  } else {
    Serial.printf("RC522 ready (version 0x%02X).\n", card_reader::version());
  }

  net::begin(onMessage);
  Serial.printf("Terminal %s, connecting to WLAN ...\n", net::terminalId());
  printHelp();
}

void loop() {
  if (Serial.available()) {
    handleCommand(Serial.readStringUntil('\n'));
  }

  net::loop();
  watchReader();

  card_reader::Uid uid;
  if (card_reader::poll(uid)) {
    showResult(remote_auth::check(uid));
  }
}

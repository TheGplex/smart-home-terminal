// NFC_DB: RFID-Zugangsprüfung für das Smart-Home-Terminal.
//
// Ablauf: Karte auflegen -> UID lesen -> Anfrage per MQTT an den Pi
//         -> erlaubt / abgelehnt / angelernt.
// Mitarbeiter und Karten werden auf dem Pi mit sht-admin verwaltet.
// Diagnose über die serielle Konsole (115200 Baud), siehe printHelp().

#include <Arduino.h>

#include "card_reader.h"
#include "net.h"
#include "remote_auth.h"

namespace {

// Der RC522 bleibt gelegentlich hängen. Er wird deshalb regelmäßig geprüft
// und zusätzlich vorsorglich neu initialisiert.
constexpr unsigned long READER_CHECK_MS = 2000;
constexpr unsigned long READER_REINIT_MS = 60000;
unsigned long lastReaderCheck = 0;
unsigned long lastReaderReinit = 0;

void watchReader() {
  unsigned long now = millis();
  if (now - lastReaderCheck < READER_CHECK_MS) return;
  lastReaderCheck = now;

  if (!card_reader::healthy()) {
    Serial.printf("RC522 antwortet nicht (0x%02X), starte neu ...\n", card_reader::version());
    card_reader::reinit();
    lastReaderReinit = now;
    Serial.println(card_reader::healthy() ? "RC522 wieder bereit." : "RC522 weiterhin tot, Verdrahtung pruefen.");
  } else if (now - lastReaderReinit > READER_REINIT_MS) {
    // Der Chip kann hängen und trotzdem eine gültige Version melden.
    card_reader::reinit();
    lastReaderReinit = now;
  }
}

void printHelp() {
  Serial.println("Befehle:");
  Serial.println("  status   WLAN, MQTT und Reader anzeigen");
  Serial.println("  reader   RC522 pruefen und neu starten");
  Serial.println("  help     diese Hilfe");
  Serial.println("Nutzer und Karten werden auf dem Pi verwaltet (sht-admin).");
}

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;

  if (line == "status") {
    net::printStatus();
    Serial.printf("Reader:   Version 0x%02X (%s)\n", card_reader::version(),
                  card_reader::healthy() ? "ok" : "keine Antwort");
  } else if (line == "reader") {
    Serial.printf("RC522 Version vorher: 0x%02X\n", card_reader::version());
    card_reader::reinit();
    Serial.printf("RC522 Version nach Neustart: 0x%02X (%s)\n", card_reader::version(),
                  card_reader::healthy() ? "ok" : "keine Antwort");
  } else {
    printHelp();
  }
}

void showResult(const remote_auth::Result& r) {
  using remote_auth::Status;
  switch (r.status) {
    case Status::Granted:
      Serial.printf("ERLAUBT: %s (%s)\n", r.name.c_str(), r.role.c_str());
      break;
    case Status::Enrolled:
      Serial.printf("ANGELERNT: Karte gehoert jetzt %s (%s)\n", r.name.c_str(), r.role.c_str());
      break;
    case Status::Denied:
      // Der Grund dient nur der Fehlersuche. Auf dem Display steht später nur "abgelehnt".
      Serial.printf("ABGELEHNT (%s)\n", r.reason.c_str());
      break;
    case Status::Error:
      Serial.printf("FEHLER vom Pi: %s\n", r.reason.c_str());
      break;
    case Status::Timeout:
      Serial.println("ABGELEHNT: keine Antwort vom Pi");
      break;
    case Status::Offline:
      Serial.println("ABGELEHNT: keine Verbindung zum Pi");
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nNFC_DB Terminal");

  if (!card_reader::begin()) {
    Serial.printf("RC522 antwortet nicht (Version 0x%02X), Verdrahtung pruefen.\n",
                  card_reader::version());
  } else {
    Serial.printf("RC522 bereit (Version 0x%02X).\n", card_reader::version());
  }

  net::begin(remote_auth::onMessage);
  Serial.printf("Terminal %s, verbinde mit WLAN ...\n", net::terminalId());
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

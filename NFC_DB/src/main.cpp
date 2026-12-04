// NFC_DB: Vorversion der RFID-Zugangsprüfung für das Smart-Home-Terminal.
//
// Ablauf: Karte auflegen -> UID lesen -> user_db::verify() -> erlaubt/abgelehnt.
// Verwaltung über die serielle Konsole (115200 Baud), siehe printHelp().

#include <Arduino.h>

#include "card_reader.h"
#include "user_db.h"

namespace {

// Wenn gesetzt, wird die nächste Karte angelernt statt geprüft.
struct Enrollment {
  bool pending;
  String name;
  String role;
  unsigned long since;
};
Enrollment enrollment{false, "", "", 0};

constexpr unsigned long ENROLL_TIMEOUT_MS = 15000;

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
  Serial.println("  enroll <Name> [Rolle]  naechste Karte anlernen (Rolle: user)");
  Serial.println("  cancel                 Anlernen abbrechen");
  Serial.println("  list                   alle Nutzer anzeigen");
  Serial.println("  del <Name>             Nutzer loeschen");
  Serial.println("  wipe                   alle Nutzer loeschen");
  Serial.println("  reader                 RC522 pruefen und neu starten");
  Serial.println("  help                   diese Hilfe");
}

void printUser(const user_db::User& u) {
  Serial.printf("  %s (%s)\n", u.name.c_str(), u.role.c_str());
}

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;

  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  arg.trim();

  if (cmd == "enroll") {
    int sp2 = arg.indexOf(' ');
    String name = sp2 < 0 ? arg : arg.substring(0, sp2);
    String role = sp2 < 0 ? "user" : arg.substring(sp2 + 1);
    role.trim();
    if (name.isEmpty()) {
      Serial.println("Verwendung: enroll <Name> [Rolle]");
      return;
    }
    enrollment = {true, name, role, millis()};
    Serial.printf("Karte fuer %s (%s) auflegen ...\n", name.c_str(), role.c_str());
  } else if (cmd == "cancel") {
    enrollment.pending = false;
    Serial.println("Anlernen abgebrochen.");
  } else if (cmd == "list") {
    size_t n = user_db::forEach(printUser);
    Serial.printf("%u Nutzer.\n", static_cast<unsigned>(n));
  } else if (cmd == "del") {
    Serial.println(user_db::remove(arg) ? "Geloescht." : "Nicht gefunden.");
  } else if (cmd == "reader") {
    Serial.printf("RC522 Version vorher: 0x%02X\n", card_reader::version());
    card_reader::reinit();
    Serial.printf("RC522 Version nach Neustart: 0x%02X (%s)\n", card_reader::version(),
                  card_reader::healthy() ? "ok" : "keine Antwort");
  } else if (cmd == "wipe") {
    user_db::wipe();
    Serial.println("Alle Nutzer geloescht.");
  } else {
    printHelp();
  }
}

void handleEnroll(const card_reader::Uid& uid) {
  enrollment.pending = false;
  switch (user_db::enroll(uid, enrollment.name, enrollment.role)) {
    case user_db::EnrollResult::Ok:
      Serial.printf("Angelernt: %s\n", enrollment.name.c_str());
      break;
    case user_db::EnrollResult::AlreadyEnrolled:
      Serial.println("Diese Karte ist schon angelernt.");
      break;
    case user_db::EnrollResult::NameTaken:
      Serial.println("Name ist schon vergeben.");
      break;
    case user_db::EnrollResult::StorageError:
      Serial.println("Speichern fehlgeschlagen.");
      break;
  }
}

void handleVerify(const card_reader::Uid& uid) {
  user_db::User user;
  if (user_db::verify(uid, user)) {
    Serial.printf("ERLAUBT: %s (%s)\n", user.name.c_str(), user.role.c_str());
  } else {
    Serial.println("ABGELEHNT: unbekannte Karte");
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nNFC_DB Vorversion");

  if (!user_db::begin()) {
    Serial.println("Dateisystem-Fehler, Abbruch.");
    while (true) delay(1000);
  }

  if (!card_reader::begin()) {
    Serial.printf("RC522 antwortet nicht (Version 0x%02X), Verdrahtung pruefen.\n",
                  card_reader::version());
  } else {
    Serial.printf("RC522 bereit (Version 0x%02X).\n", card_reader::version());
  }
  printHelp();
}

void loop() {
  if (Serial.available()) {
    handleCommand(Serial.readStringUntil('\n'));
  }

  watchReader();

  if (enrollment.pending && millis() - enrollment.since > ENROLL_TIMEOUT_MS) {
    enrollment.pending = false;
    Serial.println("Anlernen abgelaufen.");
  }

  card_reader::Uid uid;
  if (!card_reader::poll(uid)) return;

  if (enrollment.pending) {
    handleEnroll(uid);
  } else {
    handleVerify(uid);
  }
}

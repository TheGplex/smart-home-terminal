// terminal_ui: Bedienoberfläche des Smart-Home-Terminals.
//
// Läuft im Wokwi-Simulator und auf dem echten LOLIN32 mit ILI9341.
// Solange die RFID-Logik noch nicht eingebunden ist, lassen sich die
// Ergebnis-Bildschirme über die serielle Konsole auslösen:
//   ok <Name>   Zutritt erlaubt
//   neu <Name>  Karte angelernt
//   nein        abgelehnt
//   offline     keine Verbindung zum Pi

#include <Arduino.h>

#include "hal.h"
#include "ui.h"

namespace {

void handleCommand(String line) {
  line.trim();
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);

  if (cmd == "ok") {
    ui::showResult(ui::Result::Granted, arg.isEmpty() ? "Gabriel B." : arg.c_str());
  } else if (cmd == "neu") {
    ui::showResult(ui::Result::Enrolled, arg.isEmpty() ? "Gabriel B." : arg.c_str());
  } else if (cmd == "nein") {
    ui::showResult(ui::Result::Denied);
  } else if (cmd == "offline") {
    ui::showResult(ui::Result::Offline);
  } else {
    Serial.println("Befehle: ok <Name> | neu <Name> | nein | offline");
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  hal::begin();
  ui::begin();
  ui::setStatus("terminal1  |  Demo");
  Serial.println("terminal_ui bereit. Befehle: ok <Name> | neu <Name> | nein | offline");
}

void loop() {
  if (Serial.available()) {
    handleCommand(Serial.readStringUntil('\n'));
  }
  hal::loop();
  delay(5);
}

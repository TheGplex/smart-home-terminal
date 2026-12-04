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

// Zeilenpuffer für die Konsole. Das Wokwi-Terminal schickt jedes Zeichen
// einzeln und zeigt Getipptes nicht an, deshalb Echo und Zeilenende selbst.
String inputLine;

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;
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

void readConsole() {
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (!inputLine.isEmpty()) {
        Serial.println();
        handleCommand(inputLine);
        inputLine = "";
      }
    } else if (c == '\b' || c == 127) {  // Rücktaste
      if (!inputLine.isEmpty()) {
        inputLine.remove(inputLine.length() - 1);
        Serial.print("\b \b");
      }
    } else if (inputLine.length() < 64) {
      inputLine += c;
      Serial.print(c);
    }
  }
}

void onCall(const char* target) {
  Serial.print("Anruf an ");
  Serial.print(target);
  Serial.println(" (Demo, SIP folgt)");
}

void onHangup() {
  Serial.println("Aufgelegt");
}

void onBrightness(uint8_t percent) {
  // Am echten Board später PWM auf den Beleuchtungs-Pin des Displays.
  Serial.print("Helligkeit ");
  Serial.print(percent);
  Serial.println(" %");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  hal::begin();
  ui::begin();
  ui::setStatus("terminal1  |  Demo");
  ui::setInfo(ui::Info::Terminal, "terminal1");
  ui::setInfo(ui::Info::Wlan, "Demo (Simulator)");
  ui::setInfo(ui::Info::Mqtt, "nicht verbunden");
  ui::setInfo(ui::Info::Reader, "nicht verbunden");
  ui::onCall(onCall);
  ui::onHangup(onHangup);
  ui::onBrightness(onBrightness);
  Serial.println("terminal_ui bereit. Befehle: ok <Name> | neu <Name> | nein | offline");
}

void loop() {
  readConsole();
  hal::loop();
  delay(5);
}

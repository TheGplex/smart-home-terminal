// terminal_ui: Bedienoberfläche des Smart-Home-Terminals.
//
// Läuft im Wokwi-Simulator und auf dem echten LOLIN32 mit ILI9341. Solange
// RFID und MQTT noch nicht eingebunden sind, spielt diese Datei die Zentrale
// mit Demo-Personen nach. Befehle in der seriellen Konsole:
//   ok <Name>      Karte: <Name> meldet sich hier an
//   bye <Name>     Karte: <Name> meldet sich ab
//   online <Name>  <Name> meldet sich an einem anderen Terminal an
//   weg <Name>     <Name> ist offline
//   nein           Karte abgelehnt
//   offline        keine Verbindung zur Zentrale

#include <Arduino.h>

#include "hal.h"
#include "ui.h"

namespace {

// ---------- Demo-Zentrale ----------

struct DemoPerson {
  int id;
  const char* name;
  bool online;
  bool here;
  const char* place;
};

DemoPerson demo[] = {
    {1, "Gabriel B.", true, true, "terminal1"},
    {2, "Reinhard D.", true, false, "Werkstatt"},
    {3, "Mia K.", false, false, ""},
    {4, "Jonas W.", true, false, "Buero"},
};
constexpr size_t DEMO_COUNT = sizeof(demo) / sizeof(demo[0]);

void publishPeople() {
  ui::Person list[DEMO_COUNT];
  for (size_t i = 0; i < DEMO_COUNT; i++) {
    list[i] = {demo[i].id, demo[i].name, demo[i].online, demo[i].here, demo[i].place};
  }
  ui::setPeople(list, DEMO_COUNT);
}

DemoPerson* findByName(const String& name) {
  for (DemoPerson& p : demo) {
    if (name.equalsIgnoreCase(p.name) || String(p.name).startsWith(name)) return &p;
  }
  return nullptr;
}

DemoPerson* findById(int id) {
  for (DemoPerson& p : demo) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

// ---------- Konsole ----------

// Zeilenpuffer. Das Wokwi-Terminal schickt jedes Zeichen einzeln und zeigt
// Getipptes nicht an, deshalb Echo und Zeilenende selbst.
String inputLine;

void printHelp() {
  Serial.println("Befehle: ok <Name> | bye <Name> | online <Name> | weg <Name> | nein | offline");
}

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  arg.trim();

  if (cmd == "nein") {
    ui::showResult(ui::Result::Denied);
    return;
  }
  if (cmd == "offline") {
    ui::showResult(ui::Result::Offline);
    return;
  }

  DemoPerson* p = findByName(arg);
  if (p == nullptr) {
    printHelp();
    return;
  }
  if (cmd == "ok") {
    p->online = true;
    p->here = true;
    p->place = "terminal1";
    ui::showResult(ui::Result::Granted, p->name);
  } else if (cmd == "bye") {
    p->online = false;
    p->here = false;
    ui::showResult(ui::Result::LoggedOut, p->name);
  } else if (cmd == "online") {
    p->online = true;
    p->here = false;
    p->place = "Werkstatt";
  } else if (cmd == "weg") {
    p->online = false;
    p->here = false;
  } else {
    printHelp();
    return;
  }
  publishPeople();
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

// ---------- Bedienaktionen aus der UI ----------

void onCall(int id) {
  DemoPerson* p = findById(id);
  Serial.print("Anruf an ");
  Serial.print(p ? p->name : "?");
  Serial.println(" (Demo, SIP folgt)");
}

void onHangup() {
  Serial.println("Aufgelegt");
}

void onVoice(int id, ui::VoiceAction action) {
  DemoPerson* p = findById(id);
  const char* what = action == ui::VoiceAction::Start  ? "Aufnahme gestartet"
                     : action == ui::VoiceAction::Send ? "gesendet"
                                                       : "abgebrochen";
  Serial.print("Sprachnachricht an ");
  Serial.print(p ? p->name : "?");
  Serial.print(": ");
  Serial.println(what);
}

void onLogout(int id) {
  // Später: Anfrage an den Pi, erst nach dessen Bestätigung abmelden.
  DemoPerson* p = findById(id);
  if (p == nullptr) return;
  p->online = false;
  p->here = false;
  publishPeople();
  ui::showResult(ui::Result::LoggedOut, p->name);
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
  ui::onVoice(onVoice);
  ui::onLogout(onLogout);
  ui::onBrightness(onBrightness);
  publishPeople();

  Serial.println("terminal_ui bereit (Demo-Personen).");
  printHelp();
}

void loop() {
  readConsole();
  hal::loop();
  delay(5);
}

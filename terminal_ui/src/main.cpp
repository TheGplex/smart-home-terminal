// terminal_ui: user interface of the Smart Home Terminal.
//
// Runs in the Wokwi simulator and on the real LOLIN32 with an ILI9341. Until
// RFID and MQTT are integrated, this file simulates the central server with
// demo people. Commands on the serial console:
//   ok <name>      card: <name> logs in here
//   bye <name>     card: <name> logs out
//   online <name>  <name> logs in at another terminal
//   away <name>    <name> goes offline
//   deny           card denied
//   offline        no connection to the server

#include <Arduino.h>

#include "hal.h"
#include "ui.h"

namespace {

// ---------- demo server ----------

struct DemoPerson {
  int id;
  const char* name;
  bool online;
  bool here;
  const char* place;
};

DemoPerson demo[] = {
    {1, "Gabriel B.", true, true, "terminal1"},
    {2, "Reinhard D.", true, false, "Workshop"},
    {3, "Mia K.", false, false, ""},
    {4, "Jonas W.", true, false, "Office"},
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

// ---------- console ----------

// Line buffer. The Wokwi terminal sends every character separately and does
// not show what is typed, so echo and line endings are handled here.
String inputLine;

void printHelp() {
  Serial.println("Commands: ok <name> | bye <name> | online <name> | away <name> | deny | offline");
}

void handleCommand(String line) {
  line.trim();
  if (line.isEmpty()) return;
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  arg.trim();

  if (cmd == "deny") {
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
    p->place = "Workshop";
  } else if (cmd == "away") {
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
    } else if (c == '\b' || c == 127) {  // backspace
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

// ---------- user actions from the UI ----------

void onCall(int id) {
  DemoPerson* p = findById(id);
  Serial.print("Calling ");
  Serial.print(p ? p->name : "?");
  Serial.println(" (demo, SIP to follow)");
}

void onHangup() {
  Serial.println("Hung up");
}

void onVoice(int id, ui::VoiceAction action) {
  DemoPerson* p = findById(id);
  const char* what = action == ui::VoiceAction::Start  ? "recording started"
                     : action == ui::VoiceAction::Send ? "sent"
                                                       : "cancelled";
  Serial.print("Voice message to ");
  Serial.print(p ? p->name : "?");
  Serial.print(": ");
  Serial.println(what);
}

void onLogout(int id) {
  // Later: request to the Pi, log out only after its confirmation.
  DemoPerson* p = findById(id);
  if (p == nullptr) return;
  p->online = false;
  p->here = false;
  publishPeople();
  ui::showResult(ui::Result::LoggedOut, p->name);
}

void onBrightness(uint8_t percent) {
  // On the real board: PWM on the display's backlight pin later.
  Serial.print("Brightness ");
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
  ui::setInfo(ui::Info::Mqtt, "not connected");
  ui::setInfo(ui::Info::Reader, "not connected");
  ui::onCall(onCall);
  ui::onHangup(onHangup);
  ui::onVoice(onVoice);
  ui::onLogout(onLogout);
  ui::onBrightness(onBrightness);
  publishPeople();

  Serial.println("terminal_ui ready (demo people).");
  printHelp();
}

void loop() {
  readConsole();
  hal::loop();
  delay(5);
}

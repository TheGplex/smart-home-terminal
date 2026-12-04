#include "presence.h"

#include <ArduinoJson.h>

#include "net.h"

namespace presence {

namespace {

constexpr unsigned long TIMEOUT_MS = 3000;

Person people[MAX_PEOPLE];
size_t peopleCount = 0;
bool haveList = false;

uint32_t nextReq = 1;
uint32_t waitingFor = 0;  // 0 = keine offene Anfrage
bool answered = false;
bool answerOk = false;
String answerReason;

}  // namespace

void onPresence(const uint8_t* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(payload), len)) return;

  size_t n = 0;
  for (JsonObject p : doc["people"].as<JsonArray>()) {
    if (n >= MAX_PEOPLE) break;
    people[n].id = p["id"] | 0;
    people[n].name = p["name"] | "?";
    people[n].online = p["online"] | false;
    people[n].terminal = p["terminal"] | "";
    people[n].place = p["place"] | "";
    n++;
  }
  peopleCount = n;
  haveList = true;
}

void onSessionResponse(const uint8_t* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(payload), len)) return;
  uint32_t req = doc["req"] | 0u;
  if (waitingFor == 0 || req != waitingFor) return;

  answerOk = strcmp(doc["result"] | "", "ok") == 0;
  answerReason = doc["reason"] | "";
  answered = true;
}

size_t count() { return peopleCount; }
const Person& at(size_t i) { return people[i]; }
bool received() { return haveList; }

bool logout(int employeeId, String& reason) {
  if (!net::connected()) {
    reason = "keine Verbindung zum Pi";
    return false;
  }

  waitingFor = nextReq++;
  if (nextReq == 0) nextReq = 1;
  answered = false;

  JsonDocument doc;
  doc["req"] = waitingFor;
  doc["action"] = "logout";
  doc["employee"] = employeeId;
  char payload[96];
  serializeJson(doc, payload, sizeof(payload));

  String topic = String("sht/terminal/") + net::terminalId() + "/session/request";
  if (!net::publish(topic.c_str(), payload)) {
    waitingFor = 0;
    reason = "keine Verbindung zum Pi";
    return false;
  }

  unsigned long start = millis();
  while (!answered && millis() - start < TIMEOUT_MS) {
    net::loop();
    delay(5);
  }
  waitingFor = 0;

  if (!answered) {
    reason = "keine Antwort vom Pi";
    return false;
  }
  reason = answerReason;
  return answerOk;
}

}  // namespace presence

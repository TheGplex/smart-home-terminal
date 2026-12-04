#include "remote_auth.h"

#include <ArduinoJson.h>

#include "net.h"

namespace remote_auth {

namespace {

constexpr unsigned long TIMEOUT_MS = 3000;

uint32_t nextReq = 1;
uint32_t waitingFor = 0;  // 0 = keine offene Anfrage
bool answered = false;
Result answer;

Status parseStatus(const char* s) {
  if (strcmp(s, "granted") == 0) return Status::Granted;
  if (strcmp(s, "enrolled") == 0) return Status::Enrolled;
  if (strcmp(s, "denied") == 0) return Status::Denied;
  return Status::Error;
}

}  // namespace

void onMessage(const char* topic, const uint8_t* payload, unsigned int len) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(payload), len)) return;

  // Nur die Antwort auf die gerade offene Anfrage zählt. Verspätete
  // Antworten auf alte Anfragen werden ignoriert.
  uint32_t req = doc["req"] | 0u;
  if (waitingFor == 0 || req != waitingFor) return;

  answer.status = parseStatus(doc["result"] | "");
  answer.name = doc["name"] | "";
  answer.role = doc["role"] | "";
  answer.reason = doc["reason"] | "";
  answer.session = doc["session"] | "";
  answered = true;
}

Result check(const card_reader::Uid& uid) {
  if (!net::connected()) {
    return {Status::Offline, "", "", "", ""};
  }

  waitingFor = nextReq++;
  if (nextReq == 0) nextReq = 1;  // 0 ist reserviert
  answered = false;

  JsonDocument doc;
  doc["req"] = waitingFor;
  doc["uid"] = card_reader::toHex(uid);
  char payload[96];
  serializeJson(doc, payload, sizeof(payload));

  String topic = String("sht/terminal/") + net::terminalId() + "/rfid/request";
  if (!net::publish(topic.c_str(), payload)) {
    waitingFor = 0;
    return {Status::Offline, "", "", "", ""};
  }

  unsigned long start = millis();
  while (!answered && millis() - start < TIMEOUT_MS) {
    net::loop();
    delay(5);
  }
  waitingFor = 0;

  if (!answered) return {Status::Timeout, "", "", "", ""};
  return answer;
}

}  // namespace remote_auth

#include "protocol.h"

#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>

namespace protocol {

namespace {

void copy(char* dst, size_t size, const char* src) {
  snprintf(dst, size, "%s", src ? src : "");
}

// "sht/terminal/<id>/" followed by the rest, or nullptr.
const char* afterTerminalPrefix(const char* topic, const char* terminalId) {
  static const char PREFIX[] = "sht/terminal/";
  size_t p = sizeof(PREFIX) - 1;
  size_t idLen = strlen(terminalId);
  if (strncmp(topic, PREFIX, p) != 0) return nullptr;
  if (strncmp(topic + p, terminalId, idLen) != 0) return nullptr;
  if (topic[p + idLen] != '/') return nullptr;
  return topic + p + idLen + 1;
}

}  // namespace

Topic classify(const char* topic, const char* terminalId) {
  if (strcmp(topic, PRESENCE_TOPIC) == 0) return Topic::Presence;
  const char* rest = afterTerminalPrefix(topic, terminalId);
  if (!rest) return Topic::Unknown;
  if (strcmp(rest, "rfid/response") == 0) return Topic::CardResponse;
  if (strcmp(rest, "session/response") == 0) return Topic::SessionResponse;
  return Topic::Unknown;
}

void requestTopic(char* out, size_t size, const char* terminalId, const char* kind) {
  snprintf(out, size, "sht/terminal/%s/%s/request", terminalId, kind);
}

void responseFilter(char* out, size_t size, const char* terminalId) {
  snprintf(out, size, "sht/terminal/%s/+/response", terminalId);
}

bool buildCardRequest(char* out, size_t size, uint32_t req, const char* uidHex) {
  JsonDocument doc;
  doc["req"] = req;
  doc["uid"] = uidHex;
  return serializeJson(doc, out, size) < size;
}

bool buildLogoutRequest(char* out, size_t size, uint32_t req, int employeeId) {
  JsonDocument doc;
  doc["req"] = req;
  doc["action"] = "logout";
  doc["employee"] = employeeId;
  return serializeJson(doc, out, size) < size;
}

bool parseCardResponse(const uint8_t* data, size_t len, CardResponse& out) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(data), len)) return false;

  out.req = doc["req"] | 0u;
  const char* result = doc["result"] | "";
  if (strcmp(result, "granted") == 0) out.status = CardStatus::Granted;
  else if (strcmp(result, "enrolled") == 0) out.status = CardStatus::Enrolled;
  else if (strcmp(result, "denied") == 0) out.status = CardStatus::Denied;
  else out.status = CardStatus::Error;
  // Older servers send no session field: treat as login.
  out.login = strcmp(doc["session"] | "login", "logout") != 0;
  copy(out.name, sizeof(out.name), doc["name"] | "");
  copy(out.role, sizeof(out.role), doc["role"] | "");
  copy(out.reason, sizeof(out.reason), doc["reason"] | "");
  return true;
}

bool parseSessionResponse(const uint8_t* data, size_t len, SessionResponse& out) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(data), len)) return false;
  out.req = doc["req"] | 0u;
  out.ok = strcmp(doc["result"] | "", "ok") == 0;
  copy(out.reason, sizeof(out.reason), doc["reason"] | "");
  return true;
}

bool parsePresence(const uint8_t* data, size_t len, PresenceList& out) {
  JsonDocument doc;
  if (deserializeJson(doc, reinterpret_cast<const char*>(data), len)) return false;

  size_t n = 0;
  for (JsonObject p : doc["people"].as<JsonArray>()) {
    if (n >= MAX_PEOPLE) break;
    Person& dst = out.people[n++];
    dst.id = p["id"] | 0;
    dst.online = p["online"] | false;
    copy(dst.name, sizeof(dst.name), p["name"] | "?");
    copy(dst.terminal, sizeof(dst.terminal), p["terminal"] | "");
    copy(dst.place, sizeof(dst.place), p["place"] | "");
  }
  out.count = n;
  return true;
}

}  // namespace protocol

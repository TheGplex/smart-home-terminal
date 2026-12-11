#include "demo_server.h"

#include <ArduinoJson.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "protocol.h"

namespace demo {

namespace {

// Case-insensitive: does name start with prefix?
bool startsWithIgnoreCase(const char* name, const char* prefix) {
  if (!*prefix) return false;
  for (; *prefix; name++, prefix++) {
    if (!*name || tolower(static_cast<unsigned char>(*name)) != tolower(static_cast<unsigned char>(*prefix))) {
      return false;
    }
  }
  return true;
}

bool endsWith(const char* s, const char* suffix) {
  size_t a = strlen(s), b = strlen(suffix);
  return a >= b && strcmp(s + a - b, suffix) == 0;
}

}  // namespace

Server::Server(const char* terminalId, const char* place)
    : terminalId_(terminalId),
      place_(place),
      people_{{1, "Gabriel B.", "DE000001", terminalId, place},
              {2, "Reinhard D.", "DE000002", "terminal2", "Workshop"},
              {3, "Mia K.", "DE000003", nullptr, ""},
              {4, "Jonas W.", "DE000004", "terminal3", "Office"}} {}

Server::Person* Server::find(const char* name) {
  for (Person& p : people_) {
    if (startsWithIgnoreCase(p.name, name)) return &p;
  }
  return nullptr;
}

const Server::Person* Server::find(const char* name) const {
  return const_cast<Server*>(this)->find(name);
}

Server::Person* Server::findByUid(const char* uid) {
  for (Person& p : people_) {
    if (strcmp(p.uid, uid) == 0) return &p;
  }
  return nullptr;
}

Server::Person* Server::findById(int id) {
  for (Person& p : people_) {
    if (p.id == id) return &p;
  }
  return nullptr;
}

void Server::enqueue(const char* topic, const char* payload) {
  if (queued_ >= QUEUE) return;  // like a lost message
  snprintf(queue_[queued_].topic, sizeof(queue_[queued_].topic), "%s", topic);
  snprintf(queue_[queued_].payload, sizeof(queue_[queued_].payload), "%s", payload);
  queued_++;
}

void Server::loop() {
  // Copy first: the handler may publish and enqueue new messages.
  size_t n = queued_;
  static Message pending[QUEUE];
  memcpy(pending, queue_, n * sizeof(Message));
  queued_ = 0;
  for (size_t i = 0; i < n && handler_; i++) {
    handler_(pending[i].topic, reinterpret_cast<const uint8_t*>(pending[i].payload),
             strlen(pending[i].payload));
  }
}

bool Server::publish(const char* topic, const char* payload) {
  if (!up_) return false;
  if (endsWith(topic, "/rfid/request")) answerCard(payload);
  else if (endsWith(topic, "/session/request")) answerSession(payload);
  return true;
}

void Server::answerCard(const char* payload) {
  JsonDocument in;
  if (deserializeJson(in, payload)) return;
  JsonDocument out;
  out["req"] = in["req"] | 0u;

  Person* p = findByUid(in["uid"] | "");
  if (!p) {
    out["result"] = "denied";
    out["reason"] = "unknown_card";
  } else {
    bool here = p->terminal && strcmp(p->terminal, terminalId_) == 0;
    p->terminal = here ? nullptr : terminalId_;
    p->place = here ? "" : place_;
    out["result"] = "granted";
    out["name"] = p->name;
    out["role"] = p->id == 1 ? "admin" : "user";
    out["session"] = here ? "logout" : "login";
  }

  char topic[protocol::TOPIC_LEN];
  char buf[256];
  snprintf(topic, sizeof(topic), "sht/terminal/%s/rfid/response", terminalId_);
  serializeJson(out, buf, sizeof(buf));
  enqueue(topic, buf);
  if (p) publishPresence();
}

void Server::answerSession(const char* payload) {
  JsonDocument in;
  if (deserializeJson(in, payload)) return;
  JsonDocument out;
  out["req"] = in["req"] | 0u;

  Person* p = findById(in["employee"] | 0);
  bool here = p && p->terminal && strcmp(p->terminal, terminalId_) == 0;
  if (here) {
    p->terminal = nullptr;
    p->place = "";
    out["result"] = "ok";
  } else {
    out["result"] = "error";
    out["reason"] = "not_logged_in_here";
  }

  char topic[protocol::TOPIC_LEN];
  char buf[128];
  snprintf(topic, sizeof(topic), "sht/terminal/%s/session/response", terminalId_);
  serializeJson(out, buf, sizeof(buf));
  enqueue(topic, buf);
  if (here) publishPresence();
}

void Server::publishPresence() {
  if (!up_) return;
  JsonDocument doc;
  JsonArray list = doc["people"].to<JsonArray>();
  for (const Person& p : people_) {
    JsonObject o = list.add<JsonObject>();
    o["id"] = p.id;
    o["name"] = p.name;
    o["online"] = p.terminal != nullptr;
    if (p.terminal) {
      o["terminal"] = p.terminal;
      o["place"] = p.place;
    }
  }
  char buf[sizeof(Message::payload)];
  serializeJson(doc, buf, sizeof(buf));
  enqueue(protocol::PRESENCE_TOPIC, buf);
}

const char* Server::uidFor(const char* name) const {
  const Person* p = find(name);
  return p ? p->uid : nullptr;
}

bool Server::setElsewhere(const char* name, bool online) {
  Person* p = find(name);
  if (!p) return false;
  p->terminal = online ? "terminal2" : nullptr;
  p->place = online ? "Workshop" : "";
  publishPresence();
  return true;
}

void Server::setConnected(bool up) {
  up_ = up;
  if (!up) queued_ = 0;
  // The retained presence list arrives again after reconnecting.
  if (up) publishPresence();
}

}  // namespace demo

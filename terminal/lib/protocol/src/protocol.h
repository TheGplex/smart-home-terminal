#pragma once

#include <stddef.h>
#include <stdint.h>

// MQTT protocol between terminal and Pi (pi_server/docs/protocol.md).
// Plain C++ and ArduinoJson only, so it builds and is tested on the PC.
namespace protocol {

constexpr size_t NAME_LEN = 32;
constexpr size_t REASON_LEN = 40;
constexpr size_t ID_LEN = 24;
constexpr size_t MAX_PEOPLE = 32;
constexpr size_t TOPIC_LEN = 64;
constexpr size_t PAYLOAD_LEN = 96;

enum class CardStatus { Granted, Enrolled, Denied, Error };

struct CardResponse {
  uint32_t req;
  CardStatus status;
  bool login;  // with Granted: true = logged in, false = logged out
  char name[NAME_LEN];
  char role[8];
  char reason[REASON_LEN];
};

struct SessionResponse {
  uint32_t req;
  bool ok;
  char reason[REASON_LEN];
};

struct Person {
  int id;
  bool online;
  char name[NAME_LEN];
  char terminal[ID_LEN];  // only when online
  char place[NAME_LEN];   // terminal name, only when online
};

struct PresenceList {
  size_t count;
  Person people[MAX_PEOPLE];
};

enum class Topic { Unknown, CardResponse, SessionResponse, Presence };

// Which message is this? Responses for other terminals count as Unknown.
Topic classify(const char* topic, const char* terminalId);

// "sht/terminal/<id>/<kind>/request"
void requestTopic(char* out, size_t size, const char* terminalId, const char* kind);
// "sht/terminal/<id>/+/response"
void responseFilter(char* out, size_t size, const char* terminalId);
constexpr const char* PRESENCE_TOPIC = "sht/presence";

// Build request payloads. Return false if the buffer is too small.
bool buildCardRequest(char* out, size_t size, uint32_t req, const char* uidHex);
bool buildLogoutRequest(char* out, size_t size, uint32_t req, int employeeId);

// Parse messages from the Pi. Return false for invalid JSON.
bool parseCardResponse(const uint8_t* data, size_t len, CardResponse& out);
bool parseSessionResponse(const uint8_t* data, size_t len, SessionResponse& out);
bool parsePresence(const uint8_t* data, size_t len, PresenceList& out);

}  // namespace protocol

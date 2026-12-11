#pragma once

#include <stddef.h>
#include <stdint.h>

#include "central.h"

// Stand-in for the Pi in the Wokwi simulator, where the real server cannot
// be reached. It answers card checks and logouts like the RFID service and
// publishes a presence list, so the terminal runs its normal code path.
// Plain C++ (no Arduino), tested on the PC.
namespace demo {

using MessageHandler = void (*)(const char* topic, const uint8_t* payload, size_t len);

class Server : public central::Transport {
 public:
  static constexpr const char* UNKNOWN_UID = "DEADBEEF";

  Server(const char* terminalId, const char* place);

  void setHandler(MessageHandler handler) { handler_ = handler; }

  // Delivers queued answers to the handler, like a broker would.
  void loop();

  bool connected() override { return up_; }
  bool publish(const char* topic, const char* payload) override;
  const char* terminalId() override { return terminalId_; }

  // ---- for the demo console ----

  // Card UID of a demo person; the name may be abbreviated ("mia").
  // nullptr if nobody matches.
  const char* uidFor(const char* name) const;
  // Person logs in at another terminal (true) or goes offline (false).
  bool setElsewhere(const char* name, bool online);
  // Simulates losing / regaining the connection to the Pi.
  void setConnected(bool up);
  void publishPresence();

 private:
  struct Person {
    int id;
    const char* name;
    const char* uid;
    const char* terminal;  // nullptr = offline
    const char* place;
  };
  struct Message {
    char topic[64];
    char payload[1024];
  };
  static constexpr size_t PEOPLE = 4;
  static constexpr size_t QUEUE = 4;

  Person* find(const char* name);
  const Person* find(const char* name) const;
  Person* findByUid(const char* uid);
  Person* findById(int id);
  void enqueue(const char* topic, const char* payload);
  void answerCard(const char* payload);
  void answerSession(const char* payload);

  const char* terminalId_;
  const char* place_;
  bool up_ = true;
  MessageHandler handler_ = nullptr;
  Person people_[PEOPLE];
  Message queue_[QUEUE];
  size_t queued_ = 0;
};

}  // namespace demo

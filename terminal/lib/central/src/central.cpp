#include "central.h"

namespace central {

uint32_t Client::nextRequest() {
  uint32_t req = nextReq_++;
  if (nextReq_ == 0) nextReq_ = 1;  // 0 means "none open"
  return req;
}

void Client::finishCard(const CardEvent& event) {
  cardReq_ = 0;
  if (cardCb_) cardCb_(event);
}

void Client::finishLogout(bool ok, const char* reason) {
  int id = logoutEmployee_;
  logoutReq_ = 0;
  logoutEmployee_ = 0;
  if (logoutCb_) logoutCb_({id, ok, reason});
}

bool Client::checkCard(const char* uidHex, uint32_t nowMs) {
  if (cardReq_ != 0) return false;

  if (!transport_.connected()) {
    if (cardCb_) cardCb_({CardOutcome::Offline, "", "", ""});
    return true;
  }

  uint32_t req = nextRequest();
  char topic[protocol::TOPIC_LEN];
  char payload[protocol::PAYLOAD_LEN];
  protocol::requestTopic(topic, sizeof(topic), transport_.terminalId(), "rfid");
  if (!protocol::buildCardRequest(payload, sizeof(payload), req, uidHex) ||
      !transport_.publish(topic, payload)) {
    if (cardCb_) cardCb_({CardOutcome::Offline, "", "", ""});
    return true;
  }
  cardReq_ = req;
  cardSince_ = nowMs;
  return true;
}

bool Client::logout(int employeeId, uint32_t nowMs) {
  if (logoutReq_ != 0) return false;
  logoutEmployee_ = employeeId;

  if (!transport_.connected()) {
    finishLogout(false, "no connection to the Pi");
    return true;
  }

  uint32_t req = nextRequest();
  char topic[protocol::TOPIC_LEN];
  char payload[protocol::PAYLOAD_LEN];
  protocol::requestTopic(topic, sizeof(topic), transport_.terminalId(), "session");
  if (!protocol::buildLogoutRequest(payload, sizeof(payload), req, employeeId) ||
      !transport_.publish(topic, payload)) {
    finishLogout(false, "no connection to the Pi");
    return true;
  }
  logoutReq_ = req;
  logoutSince_ = nowMs;
  return true;
}

void Client::handleMessage(const char* topic, const uint8_t* payload, size_t len) {
  switch (protocol::classify(topic, transport_.terminalId())) {
    case protocol::Topic::CardResponse: {
      protocol::CardResponse r;
      // Only the answer to the open request counts; late answers are ignored.
      if (!protocol::parseCardResponse(payload, len, r) || cardReq_ == 0 || r.req != cardReq_) return;
      CardOutcome outcome = CardOutcome::Error;
      switch (r.status) {
        case protocol::CardStatus::Granted:
          outcome = r.login ? CardOutcome::LoggedIn : CardOutcome::LoggedOut;
          break;
        case protocol::CardStatus::Enrolled: outcome = CardOutcome::Enrolled; break;
        case protocol::CardStatus::Denied: outcome = CardOutcome::Denied; break;
        case protocol::CardStatus::Error: outcome = CardOutcome::Error; break;
      }
      finishCard({outcome, r.name, r.role, r.reason});
      break;
    }
    case protocol::Topic::SessionResponse: {
      protocol::SessionResponse r;
      if (!protocol::parseSessionResponse(payload, len, r) || logoutReq_ == 0 || r.req != logoutReq_) return;
      finishLogout(r.ok, r.reason);
      break;
    }
    case protocol::Topic::Presence:
      if (!protocol::parsePresence(payload, len, presence_)) return;
      hasPresence_ = true;
      if (presenceCb_) presenceCb_(presence_);
      break;
    case protocol::Topic::Unknown:
      break;
  }
}

void Client::poll(uint32_t nowMs) {
  if (cardReq_ != 0 && nowMs - cardSince_ >= TIMEOUT_MS) {
    finishCard({CardOutcome::Timeout, "", "", ""});
  }
  if (logoutReq_ != 0 && nowMs - logoutSince_ >= TIMEOUT_MS) {
    finishLogout(false, "no response from the Pi");
  }
}

}  // namespace central

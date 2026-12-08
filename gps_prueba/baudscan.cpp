#include "baudscan.h"

static const uint32_t kMinValid = 3;  // frases válidas mínimas para dar una velocidad por buena

BaudScanner::BaudScanner(const uint32_t* bauds, size_t count, uint32_t dwellMs)
    : bauds_(bauds), count_(count), dwellMs_(dwellMs) {}

void BaudScanner::start(uint32_t nowMs, uint32_t validSentences, uint32_t failedSentences) {
  index_ = 0;
  sinceMs_ = nowMs;
  sentencesAtSwitch_ = validSentences;
  failedAtSwitch_ = failedSentences;
  cycles_ = 0;
  locked_ = false;
}

bool BaudScanner::update(uint32_t nowMs, uint32_t validSentences, uint32_t failedSentences) {
  if (locked_) return false;
  const uint32_t valid = validSentences - sentencesAtSwitch_;
  const uint32_t failed = failedSentences - failedAtSwitch_;
  if (valid >= kMinValid && valid > failed) {
    locked_ = true;
    return false;
  }
  if (nowMs - sinceMs_ < dwellMs_) return false;
  index_ = (index_ + 1) % count_;
  if (index_ == 0) cycles_++;
  sinceMs_ = nowMs;
  sentencesAtSwitch_ = validSentences;
  failedAtSwitch_ = failedSentences;
  return true;
}

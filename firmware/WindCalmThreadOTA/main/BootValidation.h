// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>

namespace windcalm_ota {
// Decides whether a freshly applied OTA image (PENDING_VERIFY) is kept.
// Local progress must appear within LocalDeadlineMs, as before. A node that
// holds a Thread dataset must also re-attach to Thread: the image arrived over
// that network minutes earlier, and an image that cannot rejoin it is only
// reachable by USB. A node without a dataset (never commissioned) is not
// held to the Thread criterion.
enum class BootDecision : uint8_t { Wait, Confirm, Rollback };

class BootValidation {
 public:
  static constexpr uint32_t LocalDeadlineMs = 60000;
  static constexpr uint32_t ThreadDeadlineMs = 300000;
  BootDecision tick(uint32_t elapsedMs, bool localHealthy, bool threadProvisioned, bool threadAttached) {
    if (localHealthy) localSeen_ = true;
    if (localHealthy && (!threadProvisioned || threadAttached)) return BootDecision::Confirm;
    if (!localSeen_ && elapsedMs >= LocalDeadlineMs) return BootDecision::Rollback;
    if (elapsedMs >= ThreadDeadlineMs) return BootDecision::Rollback;
    return BootDecision::Wait;
  }
  bool localSeen() const { return localSeen_; }
 private:
  bool localSeen_ = false;
};
} // namespace windcalm_ota

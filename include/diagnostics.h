#pragma once

#include <stddef.h>
#include <stdint.h>

#include "controller.h"  // NodeState
#include "gps.h"

namespace srt {

// Operator-readable snapshot of the node, gathered by the glue from the drivers
// and controller. Formatting is pure so it can be unit-tested off-hardware.
struct DiagInfo {
  NodeState state = NodeState::AcquireGps;
  bool fix_usable = false;
  GpsFix fix{};
  int16_t rssi_dbm = 0;
  float snr_db = 0.0f;
  uint16_t battery_mv = 0;
  bool low_battery = false;
  bool slot_assigned = false;
  uint8_t slot_index = 0;
  uint32_t last_beacon_age_ms = UINT32_MAX;  // UINT32_MAX = never seen
  uint32_t uptime_s = 0;
  uint8_t fault_flags = 0;       // captured self-test flags
  const char *fw_version = "?";
};

const char *nodeStateName(NodeState state);

// Render a single human-readable status line into out (always NUL-terminated
// when cap > 0).
void formatDiagnostics(const DiagInfo &info, char *out, size_t cap);

}  // namespace srt

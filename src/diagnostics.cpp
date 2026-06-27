#include "diagnostics.h"

#include <stdio.h>

namespace srt {

const char *nodeStateName(NodeState state) {
  switch (state) {
    case NodeState::Boot:
      return "boot";
    case NodeState::SelfTest:
      return "selftest";
    case NodeState::AcquireGps:
      return "acquire";
    case NodeState::SyncToFrame:
      return "sync";
    case NodeState::Run:
      return "run";
    case NodeState::SafeShutdown:
      return "shutdown";
  }
  return "?";
}

void formatDiagnostics(const DiagInfo &info, char *out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return;
  }

  char slot[8];
  if (info.slot_assigned) {
    snprintf(slot, sizeof(slot), "%u", static_cast<unsigned>(info.slot_index));
  } else {
    snprintf(slot, sizeof(slot), "-");
  }

  char beacon[12];
  if (info.last_beacon_age_ms == UINT32_MAX) {
    snprintf(beacon, sizeof(beacon), "never");
  } else {
    snprintf(beacon, sizeof(beacon), "%lums",
             static_cast<unsigned long>(info.last_beacon_age_ms));
  }

  snprintf(out, cap,
           "SRT v%s up=%lus st=%s fix=%s sats=%u hdop=%.1f age=%lums "
           "slot=%s rssi=%ddBm snr=%.1f bat=%umV%s beacon=%s fault=0x%02X",
           info.fw_version, static_cast<unsigned long>(info.uptime_s),
           nodeStateName(info.state), info.fix_usable ? "3D" : "none",
           static_cast<unsigned>(info.fix.satellites),
           static_cast<double>(info.fix.hdop),
           static_cast<unsigned long>(info.fix.age_ms), slot,
           static_cast<int>(info.rssi_dbm), static_cast<double>(info.snr_db),
           static_cast<unsigned>(info.battery_mv), info.low_battery ? "(low)" : "",
           beacon, static_cast<unsigned>(info.fault_flags));
}

}  // namespace srt

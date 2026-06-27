#pragma once

#include <stdint.h>

namespace srt {

// Battery policy thresholds (millivolts), tuned for a single Li-ion cell.
// Above low: normal cadence. Between low and critical: reduced TX rate.
// Below critical: safe-shutdown rather than transmit unreliable data.
constexpr uint16_t kBatteryLowMv = 3400;
constexpr uint16_t kBatteryCriticalMv = 3200;

class PowerManager {
 public:
  void begin();
  void update();  // sample the battery ADC (hardware); no-op in native builds

  uint16_t batteryMillivolts() const;
  bool isLowBattery() const;
  bool isCriticalBattery() const;

  // Light-sleep until wake_at monotonic ms (computed by the controller to wake
  // just before the assigned slot). No-op when already past wake_at.
  void sleepUntil(uint64_t wake_at_ms, uint64_t now_ms);

  // Hard power-down on critical battery; does not return on hardware.
  void safeShutdown();

#ifndef ARDUINO
  void setBatteryForTest(uint16_t mv) { battery_mv_ = mv; }
#endif

 private:
  uint16_t battery_mv_ = 4000;  // nominal until first sample
};

}  // namespace srt

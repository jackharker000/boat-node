#include "gps.h"

namespace srt {

bool isFixUsable(const GpsFix &fix, const FixQualityThresholds &thresholds) {
  if (fix.type != FixType::Fix3D) {
    return false;
  }
  if (fix.satellites < thresholds.min_satellites) {
    return false;
  }
  if (fix.hdop > thresholds.max_hdop) {
    return false;
  }
  if (fix.age_ms > thresholds.max_fix_age_ms) {
    return false;
  }
  if (fix.unix_time == 0) {
    return false;
  }
  return true;
}

void GpsDriver::begin() {}

void GpsDriver::poll() {}

bool GpsDriver::latestUsableFix(GpsFix &fix) const {
  if (!isFixUsable(latest_, config().fix_thresholds)) {
    return false;
  }
  fix = latest_;
  return true;
}

}  // namespace srt


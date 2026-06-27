#include "power.h"

namespace srt {

void PowerManager::begin() {}

uint16_t PowerManager::batteryMillivolts() const {
  return 0;
}

bool PowerManager::isLowBattery() const {
  return false;
}

}  // namespace srt


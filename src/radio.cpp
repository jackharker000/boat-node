#include "radio.h"

namespace srt {

bool RadioDriver::begin() {
  return true;
}

bool RadioDriver::transmit(const UplinkPacket &) {
  return true;
}

void RadioDriver::receiveBeaconWindow(uint32_t) {}

int16_t RadioDriver::lastRssiDbm() const {
  return 0;
}

float RadioDriver::lastSnrDb() const {
  return 0.0f;
}

}  // namespace srt


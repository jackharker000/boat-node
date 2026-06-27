#pragma once

#include <stdint.h>

#include "packet.h"

namespace srt {

class RadioDriver {
 public:
  bool begin();
  bool transmit(const UplinkPacket &packet);
  void receiveBeaconWindow(uint32_t duration_ms);
  int16_t lastRssiDbm() const;
  float lastSnrDb() const;
};

}  // namespace srt


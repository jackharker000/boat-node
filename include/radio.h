#pragma once

#include <stdint.h>

#include "beacon.h"
#include "packet.h"

namespace srt {

class RadioDriver {
 public:
  // Configure the SX1262 from RadioConfig (freq/SF/BW/CR/preamble/sync word,
  // TCXO). Returns false if the radio did not initialise.
  bool begin();

  // Encode `packet` to its wire bytes and transmit. Returns false on error.
  bool transmit(const UplinkPacket &packet);

  // Listen up to duration_ms for a base beacon. If a valid beacon decodes,
  // fills `out` and returns true; otherwise returns false (timeout/CRC fail).
  bool receiveBeaconWindow(uint32_t duration_ms, Beacon &out);

  int16_t lastRssiDbm() const { return last_rssi_dbm_; }
  float lastSnrDb() const { return last_snr_db_; }

 private:
  int16_t last_rssi_dbm_ = 0;
  float last_snr_db_ = 0.0f;
};

}  // namespace srt

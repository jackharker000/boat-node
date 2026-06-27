#include "radio.h"

#include "config.h"

#ifdef ARDUINO
#include <RadioLib.h>

namespace srt {
namespace {
// SX1262 over SPI: NSS, DIO1 (IRQ), RESET, BUSY.
SX1262 g_radio = new Module(config().pins.radio_nss, config().pins.radio_dio1,
                            config().pins.radio_reset, config().pins.radio_busy);
}  // namespace

bool RadioDriver::begin() {
  const RadioConfig &rc = config().radio;
  // TCXO reference voltage (0 disables); most SX1262 modules use ~1.8 V.
  const float tcxo_v = rc.tcxo_enabled ? 1.8f : 0.0f;

  int state = g_radio.begin(rc.frequency_mhz, rc.bandwidth_khz, rc.spreading_factor,
                            rc.coding_rate, rc.sync_word, /*power dBm=*/14,
                            rc.preamble_length, tcxo_v);
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }
  // Explicit again for clarity: the sync word is a hard contract with the base
  // receiver (see PACKET_FORMAT.md).
  g_radio.setSyncWord(rc.sync_word);
  return true;
}

bool RadioDriver::transmit(const UplinkPacket &packet) {
  uint8_t buf[kUplinkPacketSize];
  const size_t n = encode(packet, buf, sizeof(buf));
  if (n == 0) {
    return false;
  }
  const int state = g_radio.transmit(buf, n);
  if (state == RADIOLIB_ERR_NONE) {
    last_rssi_dbm_ = static_cast<int16_t>(g_radio.getRSSI());
    last_snr_db_ = g_radio.getSNR();
    return true;
  }
  return false;
}

bool RadioDriver::receiveBeaconWindow(uint32_t duration_ms, Beacon &out) {
  // NOTE: this blocking single-shot receive() returns on the first packet or
  // RadioLib's own timeout; bounding it to exactly duration_ms (e.g. via
  // startReceive() + a DIO1 deadline) is a hardware-side refinement.
  (void)duration_ms;
  uint8_t buf[kBeaconSize];
  g_radio.setRxBoostedGainMode(true);
  const int state = g_radio.receive(buf, sizeof(buf));
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }
  last_rssi_dbm_ = static_cast<int16_t>(g_radio.getRSSI());
  last_snr_db_ = g_radio.getSNR();
  return decodeBeacon(buf, sizeof(buf), out);
}

}  // namespace srt

#else  // native / off-hardware: safe stubs so the logic builds and tests run.

namespace srt {

bool RadioDriver::begin() { return true; }

bool RadioDriver::transmit(const UplinkPacket &packet) {
  // Validate that the packet serialises; never touch hardware here.
  uint8_t buf[kUplinkPacketSize];
  return encode(packet, buf, sizeof(buf)) == kUplinkPacketSize;
}

bool RadioDriver::receiveBeaconWindow(uint32_t, Beacon &) { return false; }

}  // namespace srt

#endif

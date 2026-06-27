#include "radio.h"

#include "config.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <RadioLib.h>

namespace srt {
namespace {
// SX1262 over SPI: NSS, DIO1 (IRQ), RESET, BUSY.
SX1262 g_radio = new Module(config().pins.radio_nss, config().pins.radio_dio1,
                            config().pins.radio_reset, config().pins.radio_busy);

// Set by RadioLib's DIO1 action when a packet finishes arriving.
volatile bool g_rx_done = false;
void IRAM_ATTR onRxDone() { g_rx_done = true; }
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
  // DIO1 raises g_rx_done when a beacon arrives (used by the RX window below).
  g_radio.setPacketReceivedAction(onRxDone);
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
  // Bounded, interrupt-driven RX window: start continuous receive, then wait
  // for the DIO1 RxDone flag up to duration_ms instead of blocking the slot
  // loop on receive(). NOTE: the IRQ/timing behaviour needs on-hardware
  // verification; it is exercised only in compilation here.
  uint8_t buf[kBeaconMaxSize];
  g_radio.setRxBoostedGainMode(true);
  g_rx_done = false;

  int state = g_radio.startReceive();
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  const uint32_t start = millis();
  while (!g_rx_done && (millis() - start) < duration_ms) {
    yield();
  }
  if (!g_rx_done) {
    g_radio.standby();  // window closed with nothing received
    return false;
  }

  size_t len = g_radio.getPacketLength();
  if (len == 0 || len > sizeof(buf)) {
    g_radio.standby();
    return false;
  }
  state = g_radio.readData(buf, len);
  g_radio.standby();
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  last_rssi_dbm_ = static_cast<int16_t>(g_radio.getRSSI());
  last_snr_db_ = g_radio.getSNR();
  return decodeBeacon(buf, len, out);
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

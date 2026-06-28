#include "radio.h"

#include "config.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <RadioLib.h>
#include <esp_task_wdt.h>

namespace srt {
namespace {
// SX1276 (LILYGO TTGO LoRa32) over SPI. The Module ctor for SX127x is
//   Module(cs/NSS, irq/DIO0, rst, gpio/DIO1)
// -- there is NO BUSY pin (SX127x has none). DIO0 is the TX-done / RX-done
// interrupt line on SX127x, taking the role the SX1262 gave to DIO1.
//
// LAZY init: the radio object is built on first use (inside begin()), NOT at
// static-initialization time. The previous form --
//   SX1276 g_radio = new Module(config().pins...);
// -- ran a heap allocation (new Module -> new ArduinoHal) and read config()
// BEFORE setup()/Serial.begin() during C++ global construction. Any fault there
// (or in another global ctor ordered around it) resets the chip before a single
// Serial byte can flush, which presents exactly as "ROM banner then reset, zero
// firmware output". Deferring construction to begin() guarantees nothing in this
// translation unit touches the heap, config(), or SPI pins until setup() runs.
//
// Note: Module/ArduinoHal/SX127x construction does not touch the SPI bus; the
// bus is only driven from g_radio().begin() onward, whose RadioLib reset waits
// are all timeout-bounded -- so an ABSENT or unresponsive SX1276 makes begin()
// RETURN AN ERROR after a bounded delay rather than hang forever.
SX1276 &radioInstance() {
  // Function-local statics are constructed on first call (after setup() has
  // started) and live for the program's lifetime.
  // Module(cs=NSS, irq=DIO0, rst=RESET, gpio=DIO1) -- no BUSY arg for SX127x.
  static Module radio_module(config().pins.radio_nss, config().pins.radio_dio0,
                             config().pins.radio_reset, config().pins.radio_dio1);
  static SX1276 radio(&radio_module);
  return radio;
}

// Set by RadioLib's DIO1 action when a packet finishes arriving.
volatile bool g_rx_done = false;
void IRAM_ATTR onRxDone() { g_rx_done = true; }
}  // namespace

bool RadioDriver::begin() {
  const RadioConfig &rc = config().radio;
  const PinConfig &pins = config().pins;

  // The SX1276 lives on the VSPI/HSPI bus shared by the TTGO board. Bring the
  // bus up explicitly with the TTGO LoRa32 pin mapping BEFORE radio init so
  // RadioLib's transfers land on the right pins: SPI.begin(SCK, MISO, MOSI, SS).
  SPI.begin(pins.radio_sck, pins.radio_miso, pins.radio_mosi, pins.radio_nss);

  // SX1276::begin(freq, bw, sf, cr, syncWord, power, preambleLength, gain).
  // SX127x has no TCXO and no regulator-LDO/DCDC argument -- those SX1262-only
  // parameters are intentionally gone. gain=0 selects automatic gain control.
  int state = radioInstance().begin(rc.frequency_mhz, rc.bandwidth_khz, rc.spreading_factor,
                            rc.coding_rate, rc.sync_word, /*power dBm=*/14,
                            rc.preamble_length, /*gain=*/0);
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }
  // Explicit again for clarity: the sync word is a hard contract with the base
  // receiver (see PACKET_FORMAT.md).
  radioInstance().setSyncWord(rc.sync_word);
  radioInstance().setCRC(true);  // explicit LoRa PHY CRC ON (must match base, else RX silently drops)
  // DIO0 raises g_rx_done when a beacon arrives (used by the RX window below).
  radioInstance().setPacketReceivedAction(onRxDone);
  return true;
}

bool RadioDriver::transmit(const UplinkPacket &packet) {
  uint8_t buf[kUplinkPacketSize];
  const size_t n = encode(packet, buf, sizeof(buf));
  if (n == 0) {
    return false;
  }
  const int state = radioInstance().transmit(buf, n);
  if (state == RADIOLIB_ERR_NONE) {
    last_rssi_dbm_ = static_cast<int16_t>(radioInstance().getRSSI());
    last_snr_db_ = radioInstance().getSNR();
    return true;
  }
  return false;
}

bool RadioDriver::receiveBeaconWindow(uint32_t duration_ms, Beacon &out) {
  // Bounded, interrupt-driven RX window: start continuous receive, then wait
  // for the DIO0 RxDone flag up to duration_ms instead of blocking the slot
  // loop on receive(). NOTE: the IRQ/timing behaviour needs on-hardware
  // verification; it is exercised only in compilation here.
  uint8_t buf[kBeaconMaxSize];
  // (setRxBoostedGainMode is an SX126x-only call and does not exist on SX127x;
  // SX1276 RX LNA gain is configured via begin()'s gain parameter instead.)
  g_rx_done = false;

  int state = radioInstance().startReceive();
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  const uint32_t start = millis();
  while (!g_rx_done && (millis() - start) < duration_ms) {
    yield();
    esp_task_wdt_reset();  // long acquisition window must not starve the task WDT
  }
  if (!g_rx_done) {
    radioInstance().standby();  // window closed with nothing received
    return false;
  }

  size_t len = radioInstance().getPacketLength();
  if (len == 0 || len > sizeof(buf)) {
    radioInstance().standby();
    return false;
  }
  state = radioInstance().readData(buf, len);
  radioInstance().standby();
  if (state != RADIOLIB_ERR_NONE) {
    return false;
  }

  last_rssi_dbm_ = static_cast<int16_t>(radioInstance().getRSSI());
  last_snr_db_ = radioInstance().getSNR();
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

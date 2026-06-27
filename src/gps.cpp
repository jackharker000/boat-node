#include "gps.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <TinyGPSPlus.h>
#endif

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

#ifdef ARDUINO

namespace {
TinyGPSPlus g_parser;
HardwareSerial g_uart(1);  // UART1 for the GPS

// Genuine 2D/3D from the GSA sentence, field 2 (1=no fix, 2=2D, 3=3D). Both
// common talkers are watched: $GNGSA on multi-constellation receivers, $GPGSA
// on GPS-only. (Requires GSA to be enabled on the module — u-blox default.)
TinyGPSCustom g_gsa_gn(g_parser, "GNGSA", 2);
TinyGPSCustom g_gsa_gp(g_parser, "GPGSA", 2);

FixType parseGsaFixType() {
  const char *v = g_gsa_gn.isValid()   ? g_gsa_gn.value()
                  : g_gsa_gp.isValid() ? g_gsa_gp.value()
                                       : nullptr;
  if (v == nullptr || v[0] == '\0') {
    return FixType::None;
  }
  if (v[0] == '3') {
    return FixType::Fix3D;
  }
  if (v[0] == '2') {
    return FixType::Fix2D;
  }
  return FixType::None;
}

// Days-from-civil (Howard Hinnant's algorithm) -> Unix seconds.
uint32_t toUnixSeconds(int y, int m, int d, int hh, int mm, int ss) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = static_cast<long>(era) * 146097 + static_cast<long>(doe) - 719468;
  return static_cast<uint32_t>(days * 86400L + hh * 3600L + mm * 60L + ss);
}
}  // namespace

void GpsDriver::begin() {
  const PinConfig &pins = config().pins;
  g_uart.begin(9600, SERIAL_8N1, pins.gps_rx, pins.gps_tx);
}

void GpsDriver::poll() {
  while (g_uart.available() > 0) {
    g_parser.encode(static_cast<char>(g_uart.read()));
  }

  if (!g_parser.location.isValid() || !g_parser.location.isUpdated()) {
    return;
  }

  GpsFix f{};
  f.latitude_e7 = static_cast<int32_t>(g_parser.location.lat() * 1e7);
  f.longitude_e7 = static_cast<int32_t>(g_parser.location.lng() * 1e7);
  f.speed_cms = static_cast<uint16_t>(g_parser.speed.mps() * 100.0);
  f.course_cdeg = static_cast<uint16_t>(g_parser.course.deg() * 100.0);
  f.satellites = static_cast<uint8_t>(g_parser.satellites.value());
  f.hdop = static_cast<float>(g_parser.hdop.hdop());
  f.age_ms = g_parser.location.age();
  // Genuine 2D/3D from the GSA sentence (no longer "enough sats == 3D").
  // isFixUsable() requires Fix3D, so a 2D-only fix is correctly rejected.
  f.type = parseGsaFixType();

  if (g_parser.date.isValid() && g_parser.time.isValid()) {
    f.unix_time = toUnixSeconds(g_parser.date.year(), g_parser.date.month(),
                                g_parser.date.day(), g_parser.time.hour(),
                                g_parser.time.minute(), g_parser.time.second());
  }
  latest_ = f;
}

#else  // native / off-hardware

void GpsDriver::begin() {}
void GpsDriver::poll() {}

#endif

bool GpsDriver::latestUsableFix(GpsFix &fix) const {
  if (!isFixUsable(latest_, config().fix_thresholds)) {
    return false;
  }
  fix = latest_;
  return true;
}

}  // namespace srt

#pragma once

#include <stdint.h>

namespace srt {

enum class Region : uint8_t {
  AS923_NZ = 0,
};

struct RadioConfig {
  Region region = Region::AS923_NZ;
  float frequency_mhz = 923.2f;
  uint8_t spreading_factor = 7;
  float bandwidth_khz = 125.0f;
  uint8_t coding_rate = 5;
  uint8_t sync_word = 0x12;
  uint16_t preamble_length = 8;
  bool tcxo_enabled = true;
};

struct PinConfig {
  int gps_rx = 16;
  int gps_tx = 17;
  int gps_pps = 34;
  int radio_nss = 5;
  int radio_dio1 = 26;
  int radio_reset = 14;
  int radio_busy = 25;
  int battery_adc = 35;
  int status_led = 2;
};

struct FixQualityThresholds {
  uint8_t min_satellites = 4;
  float max_hdop = 2.5f;
  uint32_t max_fix_age_ms = 1500;
};

struct NodeConfig {
  uint16_t node_id = 1;
  uint8_t slot_index = 0;
  uint8_t slot_count = 50;
  uint32_t slot_duration_ms = 77;
  uint32_t guard_ms = 20;
  uint32_t sync_loss_timeout_ms = 3000;
  RadioConfig radio;
  PinConfig pins;
  FixQualityThresholds fix_thresholds;
};

const NodeConfig &config();

}  // namespace srt


#include <string.h>
#include <unity.h>

#include "diagnostics.h"
#include "led.h"

using srt::NodeState;

// ---- LED state machine ----

void test_led_fault_overrides_state() {
  const srt::LedPattern fault = srt::ledPatternFor(NodeState::Run, /*fault=*/true);
  TEST_ASSERT_EQUAL_UINT16(100, fault.on_ms);
  TEST_ASSERT_EQUAL_UINT16(100, fault.off_ms);
}

void test_led_patterns_are_distinct_per_state() {
  const srt::LedPattern acquire = srt::ledPatternFor(NodeState::AcquireGps, false);
  const srt::LedPattern sync = srt::ledPatternFor(NodeState::SyncToFrame, false);
  const srt::LedPattern run = srt::ledPatternFor(NodeState::Run, false);
  // Each state has a visibly different duty cycle.
  TEST_ASSERT_TRUE(acquire.on_ms != sync.on_ms || acquire.off_ms != sync.off_ms);
  TEST_ASSERT_TRUE(run.on_ms > run.off_ms);       // Run is near-solid
  TEST_ASSERT_TRUE(acquire.off_ms > acquire.on_ms);  // Acquire is a brief blip
}

void test_led_on_phase() {
  const srt::LedPattern p{100, 400};  // period 500
  TEST_ASSERT_TRUE(srt::ledOn(p, 0));
  TEST_ASSERT_TRUE(srt::ledOn(p, 99));
  TEST_ASSERT_FALSE(srt::ledOn(p, 100));
  TEST_ASSERT_FALSE(srt::ledOn(p, 499));
  TEST_ASSERT_TRUE(srt::ledOn(p, 500));  // wraps
}

void test_led_off_and_solid_edge_cases() {
  TEST_ASSERT_FALSE(srt::ledOn(srt::LedPattern{0, 1000}, 0));   // shutdown: off
  TEST_ASSERT_TRUE(srt::ledOn(srt::LedPattern{1000, 0}, 12345)); // solid on
}

// ---- Diagnostics formatting ----

void test_diag_contains_key_fields() {
  srt::DiagInfo d{};
  d.state = NodeState::Run;
  d.fix_usable = true;
  d.fix.satellites = 9;
  d.fix.hdop = 1.2f;
  d.rssi_dbm = -97;
  d.snr_db = 8.5f;
  d.battery_mv = 3850;
  d.slot_assigned = true;
  d.slot_index = 7;
  d.last_beacon_age_ms = 1500;
  d.uptime_s = 42;
  d.fault_flags = 0x04;
  d.fw_version = "1.2.3";

  char buf[256];
  srt::formatDiagnostics(d, buf, sizeof(buf));
  TEST_ASSERT_TRUE(strstr(buf, "st=run") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "fix=3D") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "sats=9") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "slot=7") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "rssi=-97dBm") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "v1.2.3") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "fault=0x04") != nullptr);
}

void test_diag_unassigned_and_no_beacon() {
  srt::DiagInfo d{};
  d.state = NodeState::AcquireGps;
  d.slot_assigned = false;
  d.last_beacon_age_ms = UINT32_MAX;
  d.fw_version = "x";
  char buf[256];
  srt::formatDiagnostics(d, buf, sizeof(buf));
  TEST_ASSERT_TRUE(strstr(buf, "slot=-") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "beacon=never") != nullptr);
  TEST_ASSERT_TRUE(strstr(buf, "fix=none") != nullptr);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_led_fault_overrides_state);
  RUN_TEST(test_led_patterns_are_distinct_per_state);
  RUN_TEST(test_led_on_phase);
  RUN_TEST(test_led_off_and_solid_edge_cases);
  RUN_TEST(test_diag_contains_key_fields);
  RUN_TEST(test_diag_unassigned_and_no_beacon);
  return UNITY_END();
}

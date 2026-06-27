#include <unity.h>

#include "config.h"
#include "controller.h"
#include "selftest.h"

using srt::ControllerInput;
using srt::ControllerOutput;
using srt::NodeController;
using srt::NodeState;

// A usable fix the controller can build packets from.
static srt::GpsFix goodFix() {
  srt::GpsFix f{};
  f.type = srt::FixType::Fix3D;
  f.satellites = 7;
  f.hdop = 1.0f;
  f.age_ms = 100;
  f.unix_time = 1751000000;
  f.latitude_e7 = -417123456;
  f.longitude_e7 = 1748765432;
  f.speed_cms = 500;
  f.course_cdeg = 9000;
  return f;
}

// A fully-synced input with a usable fix and an established epoch. Slot 0 of the
// default config: tx_open=20, tx_close=77, ToA=57 (so the only valid start is
// utc==20).  frame = 4850 ms.
static ControllerInput syncedInput(uint64_t utc_ms, uint64_t now_ms,
                                   uint8_t slot_index = 0, bool slot_assigned = true) {
  ControllerInput in{};
  in.now_ms = now_ms;
  in.utc_ms = utc_ms;
  in.pps_synced = true;
  in.fix_usable = true;
  in.fix = goodFix();
  in.epoch_valid = true;
  in.frame_epoch_ms = 0;
  in.slot_assigned = slot_assigned;
  in.slot_index = slot_index;
  in.slot_count = 50;
  in.battery_mv = 4000;
  in.low_battery = false;
  in.critical_battery = false;
  return in;
}

// Drive a fresh controller into Run (Acquire -> Sync -> Run) using out-of-slot
// time so it does not transmit on the way in.
static void driveToRun(NodeController &c) {
  c.beginAcquire();
  c.tick(syncedInput(/*utc=*/200, /*now=*/200));  // Acquire -> Sync
  c.tick(syncedInput(/*utc=*/200, /*now=*/200));  // Sync -> Run
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::Run), static_cast<int>(c.state()));
}

void test_starts_in_acquire_no_tx() {
  NodeController c(srt::config());
  c.beginAcquire();
  ControllerInput in{};  // nothing valid
  const ControllerOutput out = c.tick(in);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::AcquireGps), static_cast<int>(out.state));
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_FALSE(out.tx_enabled);
}

void test_acquire_blocks_without_both_fix_and_pps() {
  NodeController c(srt::config());
  c.beginAcquire();

  ControllerInput pps_only{};
  pps_only.pps_synced = true;
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::AcquireGps),
                    static_cast<int>(c.tick(pps_only).state));

  ControllerInput fix_only{};
  fix_only.fix_usable = true;
  fix_only.fix = goodFix();
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::AcquireGps),
                    static_cast<int>(c.tick(fix_only).state));
}

void test_acquire_to_sync_then_run() {
  NodeController c(srt::config());
  c.beginAcquire();
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::SyncToFrame),
                    static_cast<int>(c.tick(syncedInput(200, 200)).state));
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::Run),
                    static_cast<int>(c.tick(syncedInput(200, 200)).state));
}

void test_sync_drops_back_on_lost_fix() {
  NodeController c(srt::config());
  c.beginAcquire();
  c.tick(syncedInput(200, 200));  // -> Sync
  ControllerInput lost = syncedInput(200, 200);
  lost.fix_usable = false;  // lost the fix while syncing
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::AcquireGps),
                    static_cast<int>(c.tick(lost).state));
}

void test_sync_blocks_without_epoch() {
  NodeController c(srt::config());
  c.beginAcquire();
  c.tick(syncedInput(200, 200));  // -> Sync
  ControllerInput no_epoch = syncedInput(200, 200);
  no_epoch.epoch_valid = false;
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::SyncToFrame),
                    static_cast<int>(c.tick(no_epoch).state));
  TEST_ASSERT_FALSE(c.tick(no_epoch).transmit);
}

void test_transmits_inside_slot() {
  NodeController c(srt::config());
  driveToRun(c);
  const ControllerOutput out = c.tick(syncedInput(/*utc=*/20, /*now=*/1000));
  TEST_ASSERT_TRUE(out.tx_enabled);
  TEST_ASSERT_TRUE(out.transmit);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::Run), static_cast<int>(out.state));
  // Packet carries the fix and a valid-fix flag.
  TEST_ASSERT_EQUAL_UINT16(srt::config().node_id, out.packet.node_id);
  TEST_ASSERT_EQUAL_INT32(goodFix().latitude_e7, out.packet.latitude_e7);
  TEST_ASSERT_TRUE(out.packet.flags & srt::PACKET_FLAG_FIX_VALID);
  TEST_ASSERT_EQUAL_UINT16(0, out.packet.sequence);
}

void test_silent_outside_slot() {
  NodeController c(srt::config());
  driveToRun(c);
  const ControllerOutput out = c.tick(syncedInput(/*utc=*/200, /*now=*/1000));
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_FALSE(out.tx_enabled);
}

void test_no_slot_assignment_stays_silent() {
  NodeController c(srt::config());
  driveToRun(c);
  // Synced, epoch valid, in slot-0 window, but NO slot assigned -> silent.
  const ControllerOutput out =
      c.tick(syncedInput(/*utc=*/20, /*now=*/1000, /*slot=*/0, /*assigned=*/false));
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_FALSE(out.tx_enabled);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::Run), static_cast<int>(out.state));
}

void test_adopts_assigned_slot() {
  NodeController c(srt::config());
  c.beginAcquire();
  c.tick(syncedInput(200, 200, /*slot=*/3));  // Acquire -> Sync
  c.tick(syncedInput(200, 200, /*slot=*/3));  // Sync -> Run

  // Slot 3: slot_start = 3*97 = 291, tx_open = 311. Transmits there.
  const ControllerOutput in_slot = c.tick(syncedInput(/*utc=*/311, /*now=*/1000, /*slot=*/3));
  TEST_ASSERT_TRUE(in_slot.transmit);

  // Slot 0's open (utc=20) is NOT slot 3's window -> silent.
  const ControllerOutput wrong = c.tick(syncedInput(/*utc=*/20, /*now=*/1000, /*slot=*/3));
  TEST_ASSERT_FALSE(wrong.transmit);
}

void test_out_of_range_slot_no_tx() {
  NodeController c(srt::config());
  driveToRun(c);
  // slot_index 60 >= slot_count 50 -> invalid schedule -> never transmit.
  const ControllerOutput out = c.tick(syncedInput(/*utc=*/20, /*now=*/1000, /*slot=*/60));
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_FALSE(out.tx_enabled);
}

void test_run_drops_back_on_lost_pps() {
  NodeController c(srt::config());
  driveToRun(c);
  ControllerInput lost = syncedInput(20, 1000);
  lost.pps_synced = false;  // lost sync
  const ControllerOutput out = c.tick(lost);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::AcquireGps), static_cast<int>(out.state));
  TEST_ASSERT_FALSE(out.transmit);
}

void test_run_drops_to_sync_on_lost_epoch() {
  NodeController c(srt::config());
  driveToRun(c);
  ControllerInput lost = syncedInput(20, 1000);
  lost.epoch_valid = false;  // beacon disarmed / epoch lost
  const ControllerOutput out = c.tick(lost);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::SyncToFrame), static_cast<int>(out.state));
  TEST_ASSERT_FALSE(out.transmit);
}

void test_epoch_reanchor_returns_to_run() {
  NodeController c(srt::config());
  driveToRun(c);
  // Epoch goes stale (beacon missed beyond budget) -> drop to Sync, TX off.
  ControllerInput stale = syncedInput(/*utc=*/20, /*now=*/1000);
  stale.epoch_valid = false;
  const ControllerOutput dropped = c.tick(stale);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::SyncToFrame), static_cast<int>(dropped.state));
  TEST_ASSERT_FALSE(dropped.transmit);
  // A fresh valid beacon re-anchors the epoch -> back to Run.
  const ControllerOutput rearmed = c.tick(syncedInput(/*utc=*/200, /*now=*/1100));
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::Run), static_cast<int>(rearmed.state));
}

void test_selftest_fault_flag_on_uplink() {
  NodeController c(srt::config());
  c.setSelfTestFlags(srt::SELFTEST_CONFIG_FAULT);
  driveToRun(c);
  const ControllerOutput out = c.tick(syncedInput(20, 1000));
  TEST_ASSERT_TRUE(out.transmit);
  TEST_ASSERT_TRUE(out.packet.flags & srt::PACKET_FLAG_SELFTEST_FAULT);
}

void test_low_battery_flag_and_halved_rate() {
  NodeController c(srt::config());
  driveToRun(c);

  // Frame 0 slot 0: transmits, with the low-battery flag.
  ControllerInput f0 = syncedInput(/*utc=*/20, /*now=*/1000);
  f0.low_battery = true;
  const ControllerOutput o0 = c.tick(f0);
  TEST_ASSERT_TRUE(o0.transmit);
  TEST_ASSERT_TRUE(o0.packet.flags & srt::PACKET_FLAG_LOW_BATTERY);

  // Frame 1 slot 0 (utc 4870): in-window but skipped to conserve power.
  ControllerInput f1 = syncedInput(/*utc=*/4870, /*now=*/6000);
  f1.low_battery = true;
  const ControllerOutput o1 = c.tick(f1);
  TEST_ASSERT_TRUE(o1.tx_enabled);
  TEST_ASSERT_FALSE(o1.transmit);
}

void test_critical_battery_safe_shutdown() {
  NodeController c(srt::config());
  driveToRun(c);
  ControllerInput crit = syncedInput(20, 1000);
  crit.critical_battery = true;
  const ControllerOutput out = c.tick(crit);
  TEST_ASSERT_TRUE(out.safe_shutdown);
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_EQUAL(static_cast<int>(NodeState::SafeShutdown), static_cast<int>(out.state));
}

void test_sleep_hint_before_slot() {
  NodeController c(srt::config());
  driveToRun(c);
  // utc=10, slot opens at 20: should request sleep, waking ~5 ms early.
  const ControllerOutput out = c.tick(syncedInput(/*utc=*/10, /*now=*/1000));
  TEST_ASSERT_TRUE(out.sleep);
  TEST_ASSERT_FALSE(out.transmit);
  TEST_ASSERT_EQUAL_UINT64(1005, out.sleep_until_ms);  // 1000 + (10 - 5)
}

void test_sequence_increments_per_transmit() {
  NodeController c(srt::config());
  driveToRun(c);
  const ControllerOutput a = c.tick(syncedInput(20, 1000));
  // Next frame's slot 0 open is utc 4870.
  const ControllerOutput b = c.tick(syncedInput(4870, 6000));
  TEST_ASSERT_TRUE(a.transmit);
  TEST_ASSERT_TRUE(b.transmit);
  TEST_ASSERT_EQUAL_UINT16(0, a.packet.sequence);
  TEST_ASSERT_EQUAL_UINT16(1, b.packet.sequence);
}

void test_sequence_wraps_at_u16_boundary() {
  NodeController c(srt::config());
  c.setSequenceForTest(65535);
  driveToRun(c);
  // First TX uses 65535, then the counter wraps to 0 for the next.
  const ControllerOutput a = c.tick(syncedInput(/*utc=*/20, /*now=*/1000));
  const ControllerOutput b = c.tick(syncedInput(/*utc=*/4870, /*now=*/6000));
  TEST_ASSERT_TRUE(a.transmit);
  TEST_ASSERT_TRUE(b.transmit);
  TEST_ASSERT_EQUAL_UINT16(65535, a.packet.sequence);
  TEST_ASSERT_EQUAL_UINT16(0, b.packet.sequence);  // wrapped, not stuck/garbage
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_in_acquire_no_tx);
  RUN_TEST(test_sequence_wraps_at_u16_boundary);
  RUN_TEST(test_acquire_blocks_without_both_fix_and_pps);
  RUN_TEST(test_acquire_to_sync_then_run);
  RUN_TEST(test_sync_drops_back_on_lost_fix);
  RUN_TEST(test_sync_blocks_without_epoch);
  RUN_TEST(test_transmits_inside_slot);
  RUN_TEST(test_silent_outside_slot);
  RUN_TEST(test_no_slot_assignment_stays_silent);
  RUN_TEST(test_adopts_assigned_slot);
  RUN_TEST(test_out_of_range_slot_no_tx);
  RUN_TEST(test_run_drops_back_on_lost_pps);
  RUN_TEST(test_run_drops_to_sync_on_lost_epoch);
  RUN_TEST(test_epoch_reanchor_returns_to_run);
  RUN_TEST(test_selftest_fault_flag_on_uplink);
  RUN_TEST(test_low_battery_flag_and_halved_rate);
  RUN_TEST(test_critical_battery_safe_shutdown);
  RUN_TEST(test_sleep_hint_before_slot);
  RUN_TEST(test_sequence_increments_per_transmit);
  return UNITY_END();
}

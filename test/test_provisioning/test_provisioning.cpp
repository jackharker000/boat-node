#include <string.h>
#include <unity.h>

#include "config.h"
#include "provisioning.h"

using srt::applyProvisioningLine;
using srt::NodeConfig;
using srt::ProvisionResult;

void test_set_node_id_ok() {
  NodeConfig cfg{};
  char reply[64];
  const ProvisionResult r = applyProvisioningLine("set node_id 12", cfg, reply, sizeof(reply));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok), static_cast<int>(r));
  TEST_ASSERT_EQUAL_UINT16(12, cfg.node_id);
}

void test_set_node_id_rejects_reserved() {
  NodeConfig cfg{};
  cfg.node_id = 7;
  // 0 and 65535 are reserved; cfg must be left unchanged on rejection.
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set node_id 0", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set node_id 65535", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set node_id abc", cfg)));
  TEST_ASSERT_EQUAL_UINT16(7, cfg.node_id);
}

void test_set_slot_range() {
  NodeConfig cfg{};  // slot_count default 50
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok),
                    static_cast<int>(applyProvisioningLine("set slot 49", cfg)));
  TEST_ASSERT_EQUAL_UINT8(49, cfg.slot_index);
  // 50 is out of range for slot_count 50.
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set slot 50", cfg)));
  TEST_ASSERT_EQUAL_UINT8(49, cfg.slot_index);
}

void test_set_freq_and_region() {
  NodeConfig cfg{};
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok),
                    static_cast<int>(applyProvisioningLine("set freq 924.0", cfg)));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 924.0f, cfg.radio.frequency_mhz);
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set freq 999", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok),
                    static_cast<int>(applyProvisioningLine("set region as923nz", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set region eu868", cfg)));
}

void test_set_vbat_cal() {
  NodeConfig cfg{};
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok),
                    static_cast<int>(applyProvisioningLine("set vbat_cal 1950", cfg)));
  TEST_ASSERT_EQUAL_UINT16(1950, cfg.battery_scale_milli);
}

void test_show_save_unknown_empty() {
  NodeConfig cfg{};
  cfg.node_id = 5;
  char reply[96];
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Show),
                    static_cast<int>(applyProvisioningLine("show", cfg, reply, sizeof(reply))));
  TEST_ASSERT_TRUE(strstr(reply, "node_id=5") != nullptr);

  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Save),
                    static_cast<int>(applyProvisioningLine("save", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Empty),
                    static_cast<int>(applyProvisioningLine("   ", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Unknown),
                    static_cast<int>(applyProvisioningLine("frobnicate 1", cfg)));
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Unknown),
                    static_cast<int>(applyProvisioningLine("set bogus 1", cfg)));
  // 'set' missing its value is a bad argument, not unknown.
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::BadArgument),
                    static_cast<int>(applyProvisioningLine("set node_id", cfg)));
}

void test_trailing_crlf_tolerated() {
  NodeConfig cfg{};
  TEST_ASSERT_EQUAL(static_cast<int>(ProvisionResult::Ok),
                    static_cast<int>(applyProvisioningLine("set node_id 21\r\n", cfg)));
  TEST_ASSERT_EQUAL_UINT16(21, cfg.node_id);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_set_node_id_ok);
  RUN_TEST(test_set_node_id_rejects_reserved);
  RUN_TEST(test_set_slot_range);
  RUN_TEST(test_set_freq_and_region);
  RUN_TEST(test_set_vbat_cal);
  RUN_TEST(test_show_save_unknown_empty);
  RUN_TEST(test_trailing_crlf_tolerated);
  return UNITY_END();
}

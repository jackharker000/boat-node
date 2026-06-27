#include <unity.h>

#include "ota.h"

// A pending image is committed only when it was verified AND boots healthy;
// any failure rolls back.
void test_ota_accepts_only_verified_and_healthy() {
  TEST_ASSERT_TRUE(srt::otaAcceptImage(/*verified=*/true, /*ok=*/true));
  TEST_ASSERT_FALSE(srt::otaAcceptImage(/*verified=*/false, /*ok=*/true));
  TEST_ASSERT_FALSE(srt::otaAcceptImage(/*verified=*/true, /*ok=*/false));
  TEST_ASSERT_FALSE(srt::otaAcceptImage(/*verified=*/false, /*ok=*/false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ota_accepts_only_verified_and_healthy);
  return UNITY_END();
}

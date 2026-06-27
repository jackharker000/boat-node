#include "selftest.h"

#include "config.h"

namespace srt {

uint8_t SelfTest::run() {
  uint8_t flags = SELFTEST_OK;

  // Configuration sanity is checkable everywhere (including CI). Driver/radio/
  // battery faults are detected on hardware by the glue, which ORs the relevant
  // bits into the captured result before it reaches the uplink flags.
  if (!isConfigSane(config())) {
    flags |= SELFTEST_CONFIG_FAULT;
  }
  return flags;
}

}  // namespace srt

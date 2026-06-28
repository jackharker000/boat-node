#include "watchdog.h"

#ifdef ARDUINO
#include <esp_task_wdt.h>
#endif

namespace srt {

#ifdef ARDUINO

void Watchdog::begin(uint32_t timeout_ms) {
  // Reset the chip if the main loop fails to feed within the timeout.
  //
  // Clamp to a sane floor: a sub-second timeout (or a zero produced by integer
  // division of the old seconds-based API) would reset the chip before setup()
  // ever reached the first feed() -- a guaranteed boot loop.
  if (timeout_ms < 4000u) {
    timeout_ms = 4000u;
  }

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  // Core 3.x: the Arduino core already initializes the Task WDT at startup, so
  // configure it with our timeout in MILLISECONDS via the struct API. If the
  // TWDT is already initialized, reconfigure it (idempotent) instead.
  esp_task_wdt_config_t cfg = {
      .timeout_ms = timeout_ms,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  if (esp_task_wdt_init(&cfg) == ESP_ERR_INVALID_STATE) {
    esp_task_wdt_reconfigure(&cfg);
  }
#else
  // Core 2.x: legacy API takes the timeout in WHOLE SECONDS. Round up so a
  // sub-1000ms request never truncates to 0 seconds (= instant reset).
  const uint32_t timeout_s = (timeout_ms + 999u) / 1000u;
  esp_task_wdt_init(timeout_s, /*panic=*/true);
#endif

  // Subscribe the current (loop) task so a hung loop() triggers the reset.
  esp_task_wdt_add(nullptr);
}

void Watchdog::feed() { esp_task_wdt_reset(); }

#else  // native

void Watchdog::begin(uint32_t) {}
void Watchdog::feed() {}

#endif

}  // namespace srt

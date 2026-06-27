#include "watchdog.h"

#ifdef ARDUINO
#include <esp_task_wdt.h>
#endif

namespace srt {

#ifdef ARDUINO

void Watchdog::begin(uint32_t timeout_ms) {
  // Reset the chip if the main loop fails to feed within the timeout.
  esp_task_wdt_init(timeout_ms / 1000u, /*panic=*/true);
  esp_task_wdt_add(nullptr);  // subscribe the current (loop) task
}

void Watchdog::feed() { esp_task_wdt_reset(); }

#else  // native

void Watchdog::begin(uint32_t) {}
void Watchdog::feed() {}

#endif

}  // namespace srt

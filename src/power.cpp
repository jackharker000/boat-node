#include "power.h"

#include "config.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_sleep.h>
#endif

namespace srt {

bool PowerManager::isLowBattery() const { return battery_mv_ <= kBatteryLowMv; }

bool PowerManager::isCriticalBattery() const { return battery_mv_ <= kBatteryCriticalMv; }

uint16_t PowerManager::batteryMillivolts() const { return battery_mv_; }

#ifdef ARDUINO

void PowerManager::begin() {
  pinMode(config().pins.battery_adc, INPUT);
  update();
}

void PowerManager::update() {
  // 12-bit ADC, 0..3.3 V at the pin. The divider ratio is field-calibrated via
  // config().battery_scale_milli (milli-units): battery_mv = pin_mv * scale/1000.
  const int raw = analogRead(config().pins.battery_adc);
  const uint32_t pin_mv = (static_cast<uint32_t>(raw) * 3300u) / 4095u;
  battery_mv_ = static_cast<uint16_t>((pin_mv * config().battery_scale_milli) / 1000u);
}

void PowerManager::sleepUntil(uint64_t wake_at_ms, uint64_t now_ms) {
  if (wake_at_ms <= now_ms) {
    return;
  }
  const uint64_t sleep_ms = wake_at_ms - now_ms;
  esp_sleep_enable_timer_wakeup(sleep_ms * 1000ULL);  // micros
  esp_light_sleep_start();
}

void PowerManager::safeShutdown() {
  // Deep sleep with no timer wake: the unit stops transmitting until a manual
  // power cycle / charge. Fail silent beats failing loud on a flat battery.
  esp_deep_sleep_start();
}

#else  // native / off-hardware

void PowerManager::begin() {}
void PowerManager::update() {}
void PowerManager::sleepUntil(uint64_t, uint64_t) {}
void PowerManager::safeShutdown() {}

#endif

}  // namespace srt

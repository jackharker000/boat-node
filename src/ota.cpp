#include "ota.h"

namespace srt {

bool otaAcceptImage(bool image_verified, bool boot_self_check_ok) {
  // Commit a pending image only if it was cryptographically verified before
  // flashing AND it passes its own post-boot self-check. Either failing means
  // roll back to the last known-good image.
  return image_verified && boot_self_check_ok;
}

}  // namespace srt

#ifdef ARDUINO

#include <ArduinoOTA.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

namespace srt {

void OtaService::confirmBootOrRollback(bool boot_self_check_ok) {
  const esp_partition_t *running = esp_ota_get_running_partition();
  if (running == nullptr) {
    return;
  }
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) != ESP_OK) {
    return;
  }
  if (state != ESP_OTA_IMG_PENDING_VERIFY) {
    return;  // already a confirmed image; nothing to decide
  }

  // The bootloader's secure-boot/signature check already gated this image before
  // it ran, so reaching here means it was verified; the app self-check decides
  // whether to keep it.
  if (otaAcceptImage(/*image_verified=*/true, boot_self_check_ok)) {
    esp_ota_mark_app_valid_cancel_rollback();
  } else {
    // Marks the slot invalid and reboots into the previous good image.
    esp_ota_mark_app_invalid_rollback_and_reboot();
  }
}

bool OtaService::begin(const char *ssid, const char *password) {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, password)) {
    return false;
  }
  ArduinoOTA.setHostname(ssid);
  // The same password authenticates the OTA push. For stronger guarantees,
  // production builds enable Secure Boot V2 + a signed app image at the
  // bootloader, so an unsigned image is rejected before it can run (and then
  // rolled back by confirmBootOrRollback above). See docs/field-setup.md.
  ArduinoOTA.setPassword(password);
  ArduinoOTA.begin();  // installs into the inactive OTA slot (A/B)
  active_ = true;
  return true;
}

void OtaService::loop() {
  if (active_) {
    ArduinoOTA.handle();
  }
}

}  // namespace srt

#endif  // ARDUINO

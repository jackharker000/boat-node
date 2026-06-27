#pragma once

#include <stdint.h>

namespace srt {

// Pure decision shared by the OTA flow and its test: a freshly-booted *pending*
// image is committed (rollback cancelled) only if its signature/hash verified
// AND the post-boot self-check passed; otherwise it is rolled back. Off-hardware
// testable so the accept/reject rule is exercised in CI even though the flash
// machinery is not.
bool otaAcceptImage(bool image_verified, bool boot_self_check_ok);

#ifdef ARDUINO

// Dock Wi-Fi OTA with an A/B (app0/app1) partition scheme and rollback.
//
// Hardware/dock only — never exercised in CI. Firmware images go over Wi-Fi at
// the dock (or USB); they are NOT sent over LoRa. Config/slot changes use the
// beacon (items 1-2) instead.
class OtaService {
 public:
  // Call early in setup(), right after the power-on self-test (its result is the
  // boot_self_check_ok input). If the running image is pending verification,
  // commit it (cancel rollback) when boot_self_check_ok, else mark it invalid
  // and reboot into the previous good image. No-op if not a pending image or if
  // the bootloader was built without rollback support.
  void confirmBootOrRollback(bool boot_self_check_ok);

  // Bring up the dock soft-AP and OTA listener. ssid/password gate access; the
  // password also authenticates the OTA push. Returns false if Wi-Fi failed.
  bool begin(const char *ssid, const char *password);

  // Service OTA while in dock mode. Call from loop() only while active.
  void loop();

  bool active() const { return active_; }

 private:
  bool active_ = false;
};

#endif  // ARDUINO

}  // namespace srt

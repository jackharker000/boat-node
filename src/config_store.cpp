#include "config_store.h"

#ifdef ARDUINO
#include <Preferences.h>

namespace srt {
namespace config_store {
namespace {
constexpr const char *kNamespace = "srt";
}  // namespace

bool load(NodeConfig &cfg) {
  Preferences prefs;
  // Open read/WRITE so a freshly-erased chip (no "srt" namespace yet) has the
  // namespace CREATED instead of nvs_open() returning NOT_FOUND. A read-only
  // open on blank NVS fails, which previously aborted the load. If the open
  // still fails (e.g. NVS partition truly unusable), fall back to the compiled
  // defaults already in cfg and report "not provisioned" -- never block or
  // crash; the node must boot to defaults on blank NVS.
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return false;
  }
  const bool provisioned = prefs.isKey("node_id");
  if (provisioned) {
    cfg.node_id = prefs.getUShort("node_id", cfg.node_id);
    cfg.slot_index = static_cast<uint8_t>(prefs.getUChar("slot", cfg.slot_index));
    cfg.radio.region = static_cast<Region>(prefs.getUChar("region",
                                            static_cast<uint8_t>(cfg.radio.region)));
    cfg.radio.frequency_mhz = prefs.getFloat("freq", cfg.radio.frequency_mhz);
    cfg.battery_scale_milli = prefs.getUShort("vbat_cal", cfg.battery_scale_milli);
  }
  prefs.end();
  return provisioned;
}

void save(const NodeConfig &cfg) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return;
  }
  prefs.putUShort("node_id", cfg.node_id);
  prefs.putUChar("slot", cfg.slot_index);
  prefs.putUChar("region", static_cast<uint8_t>(cfg.radio.region));
  prefs.putFloat("freq", cfg.radio.frequency_mhz);
  prefs.putUShort("vbat_cal", cfg.battery_scale_milli);
  prefs.end();
}

}  // namespace config_store
}  // namespace srt

#else  // native: no NVS — compiled defaults stand in.

namespace srt {
namespace config_store {

bool load(NodeConfig &) { return false; }
void save(const NodeConfig &) {}

}  // namespace config_store
}  // namespace srt

#endif

#pragma once

#include "config.h"

namespace srt {

// Persistence for the per-unit identity / calibration so the SAME binary runs
// on every boat. On hardware this is ESP32 NVS (Preferences); off-hardware the
// calls are stubs (the compiled defaults stand in).
namespace config_store {

// Overlay any stored values onto cfg, leaving compiled defaults where unset.
// Returns true if a previously-saved config was found.
bool load(NodeConfig &cfg);

// Persist the provisionable fields of cfg to NVS.
void save(const NodeConfig &cfg);

}  // namespace config_store
}  // namespace srt

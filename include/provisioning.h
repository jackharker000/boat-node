#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"

namespace srt {

// Result of applying one dock-provisioning command line. Pure and testable so
// the parse/validate logic is exercised off-hardware; the serial/Wi-Fi front
// end (Arduino) just feeds lines in and persists on Save.
enum class ProvisionResult {
  Ok,           // a setter applied; cfg was mutated and is valid
  Show,         // 'show' requested (operator wants to see current config)
  Save,         // 'save' requested (persist to NVS)
  Empty,        // blank / whitespace-only line
  Unknown,      // unrecognised command
  BadArgument,  // recognised command, invalid argument (cfg left unchanged)
};

// Apply one provisioning command line to cfg. Recognised commands:
//   set node_id <1..65534>      stable per-unit id (0 and 65535 are reserved)
//   set slot <0..slot_count-1>  default/registration slot (beacon overrides at race)
//   set region <as923nz>        radio region
//   set freq <923.0..925.0>     channel centre frequency in MHz
//   set vbat_cal <500..4000>    battery divider scale, milli-units (see power.h)
//   show                        render current config to `reply`
//   save                        request persistence to NVS
// On Ok the value is validated BEFORE cfg is mutated; on BadArgument cfg is
// untouched. `reply` (optional) receives a short human-readable response and is
// always NUL-terminated when reply_cap > 0.
ProvisionResult applyProvisioningLine(const char *line, NodeConfig &cfg,
                                      char *reply = nullptr, size_t reply_cap = 0);

// Render the operator-facing 'show' output for cfg. Always NUL-terminates when
// cap > 0.
void formatConfigShow(const NodeConfig &cfg, char *out, size_t cap);

}  // namespace srt

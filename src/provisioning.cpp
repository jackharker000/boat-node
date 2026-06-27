#include "provisioning.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace srt {
namespace {

void setReply(char *reply, size_t cap, const char *msg) {
  if (reply && cap > 0) {
    strncpy(reply, msg, cap - 1);
    reply[cap - 1] = '\0';
  }
}

const char *regionName(Region r) {
  switch (r) {
    case Region::AS923_NZ:
      return "as923nz";
  }
  return "unknown";
}

// Parse an unsigned integer that must consume the whole token. Returns false on
// trailing junk or empty.
bool parseUint(const char *s, unsigned long &out) {
  if (s == nullptr || *s == '\0') {
    return false;
  }
  char *end = nullptr;
  const unsigned long v = strtoul(s, &end, 10);
  if (end == s || *end != '\0') {
    return false;
  }
  out = v;
  return true;
}

bool parseDouble(const char *s, double &out) {
  if (s == nullptr || *s == '\0') {
    return false;
  }
  char *end = nullptr;
  const double v = strtod(s, &end);
  if (end == s || *end != '\0') {
    return false;
  }
  out = v;
  return true;
}

}  // namespace

ProvisionResult applyProvisioningLine(const char *line, NodeConfig &cfg,
                                      char *reply, size_t reply_cap) {
  // Copy into a local buffer so we can tokenise in place.
  char buf[96];
  if (line == nullptr) {
    setReply(reply, reply_cap, "");
    return ProvisionResult::Empty;
  }
  strncpy(buf, line, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  // Strip a trailing CR/LF that a serial terminal may append.
  for (size_t i = strlen(buf); i > 0; --i) {
    const char c = buf[i - 1];
    if (c == '\n' || c == '\r') {
      buf[i - 1] = '\0';
    } else {
      break;
    }
  }

  // Tokenise into up to 3 space-separated tokens.
  const char *argv[3] = {nullptr, nullptr, nullptr};
  int argc = 0;
  char *save = nullptr;
  for (char *tok = strtok_r(buf, " \t", &save); tok != nullptr && argc < 3;
       tok = strtok_r(nullptr, " \t", &save)) {
    argv[argc++] = tok;
  }

  if (argc == 0) {
    setReply(reply, reply_cap, "");
    return ProvisionResult::Empty;
  }

  if (strcmp(argv[0], "show") == 0) {
    formatConfigShow(cfg, reply, reply_cap);
    return ProvisionResult::Show;
  }
  if (strcmp(argv[0], "save") == 0) {
    setReply(reply, reply_cap, "saved");
    return ProvisionResult::Save;
  }

  if (strcmp(argv[0], "set") != 0) {
    setReply(reply, reply_cap, "unknown command (try: set/show/save)");
    return ProvisionResult::Unknown;
  }
  if (argc < 3) {
    setReply(reply, reply_cap, "usage: set <key> <value>");
    return ProvisionResult::BadArgument;
  }

  const char *key = argv[1];
  const char *val = argv[2];

  if (strcmp(key, "node_id") == 0) {
    unsigned long v = 0;
    // 0 and 65535 are reserved/invalid; refusing them is the most a single unit
    // can do about duplicate ids — the operator uses `show` to verify the fleet.
    if (!parseUint(val, v) || v < 1 || v > 65534) {
      setReply(reply, reply_cap, "bad node_id (1..65534)");
      return ProvisionResult::BadArgument;
    }
    cfg.node_id = static_cast<uint16_t>(v);
    setReply(reply, reply_cap, "ok");
    return ProvisionResult::Ok;
  }
  if (strcmp(key, "slot") == 0) {
    unsigned long v = 0;
    if (!parseUint(val, v) || v >= cfg.slot_count) {
      setReply(reply, reply_cap, "bad slot (0..slot_count-1)");
      return ProvisionResult::BadArgument;
    }
    cfg.slot_index = static_cast<uint8_t>(v);
    setReply(reply, reply_cap, "ok");
    return ProvisionResult::Ok;
  }
  if (strcmp(key, "region") == 0) {
    if (strcmp(val, "as923nz") == 0) {
      cfg.radio.region = Region::AS923_NZ;
      setReply(reply, reply_cap, "ok");
      return ProvisionResult::Ok;
    }
    setReply(reply, reply_cap, "unknown region (as923nz)");
    return ProvisionResult::BadArgument;
  }
  if (strcmp(key, "freq") == 0) {
    double f = 0.0;
    if (!parseDouble(val, f) || f < 923.0 || f > 925.0) {
      setReply(reply, reply_cap, "bad freq (923.0..925.0 MHz)");
      return ProvisionResult::BadArgument;
    }
    cfg.radio.frequency_mhz = static_cast<float>(f);
    setReply(reply, reply_cap, "ok");
    return ProvisionResult::Ok;
  }
  if (strcmp(key, "vbat_cal") == 0) {
    unsigned long v = 0;
    if (!parseUint(val, v) || v < 500 || v > 4000) {
      setReply(reply, reply_cap, "bad vbat_cal (500..4000 milli)");
      return ProvisionResult::BadArgument;
    }
    cfg.battery_scale_milli = static_cast<uint16_t>(v);
    setReply(reply, reply_cap, "ok");
    return ProvisionResult::Ok;
  }

  setReply(reply, reply_cap, "unknown key");
  return ProvisionResult::Unknown;
}

void formatConfigShow(const NodeConfig &cfg, char *out, size_t cap) {
  if (out == nullptr || cap == 0) {
    return;
  }
  snprintf(out, cap,
           "node_id=%u slot=%u/%u region=%s freq=%.1f sync=0x%02X "
           "toa=%lu guard=%lu vbat_cal=%u",
           static_cast<unsigned>(cfg.node_id), static_cast<unsigned>(cfg.slot_index),
           static_cast<unsigned>(cfg.slot_count), regionName(cfg.radio.region),
           static_cast<double>(cfg.radio.frequency_mhz),
           static_cast<unsigned>(cfg.radio.sync_word),
           static_cast<unsigned long>(cfg.toa_ms),
           static_cast<unsigned long>(cfg.guard_ms),
           static_cast<unsigned>(cfg.battery_scale_milli));
}

}  // namespace srt

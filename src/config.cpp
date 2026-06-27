#include "config.h"

namespace srt {

const NodeConfig &config() {
  static const NodeConfig cfg{};
  return cfg;
}

}  // namespace srt


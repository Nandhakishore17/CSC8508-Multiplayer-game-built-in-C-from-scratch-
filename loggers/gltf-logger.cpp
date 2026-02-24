#include "gltf-logger.hpp"

#include "createLogger.hpp"

namespace gltf {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("GLTF", spdlog::level::trace);
}

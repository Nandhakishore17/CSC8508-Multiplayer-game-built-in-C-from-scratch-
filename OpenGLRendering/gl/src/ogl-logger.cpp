#include "gl/ogl-logger.hpp"

#include "createLogger.hpp"

namespace NCL::ogl {
  const std::shared_ptr<spdlog::logger> logger = NCL::createLogger(
      "OGL", static_cast<spdlog::level::level_enum>(RENDERER_LOG_LEVEL));
}

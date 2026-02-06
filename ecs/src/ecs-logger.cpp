#include "ecs/ecs-logger.hpp"

#include "createLogger.hpp"

namespace ecs {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("ECS", spdlog::level::trace);
}

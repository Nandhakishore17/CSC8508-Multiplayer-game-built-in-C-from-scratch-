#include "./phys-logger.hpp"

#include "createLogger.hpp"

namespace phys {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("PHYS", spdlog::level::trace);
}

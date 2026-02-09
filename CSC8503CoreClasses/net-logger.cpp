#include "./net-logger.hpp"

#include "createLogger.hpp"

namespace NET {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("NET", spdlog::level::trace);
}

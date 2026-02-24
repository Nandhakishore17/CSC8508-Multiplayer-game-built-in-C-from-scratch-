#include "ncl-logger.hpp"

#include "createLogger.hpp"

namespace NCL {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("NCL", spdlog::level::trace);
}

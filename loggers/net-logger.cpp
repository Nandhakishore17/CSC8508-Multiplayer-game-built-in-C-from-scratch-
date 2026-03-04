#include "./net-logger.hpp"

#include "createLogger.hpp"

namespace net {
  const std::shared_ptr<spdlog::logger> logger =
      NCL::createLogger("NET", spdlog::level::trace);
}

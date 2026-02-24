#pragma once

#include <spdlog/spdlog.h>

#ifndef PHYS_LOG_LEVEL
#define PHYS_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define PHYS_TRACE(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::trace, __VA_ARGS__)
#else
#define PHYS_TRACE(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define PHYS_DEBUG(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::debug, __VA_ARGS__)
#else
#define PHYS_DEBUG(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define PHYS_INFO(...)                                                         \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::info, __VA_ARGS__)
#else
#define PHYS_INFO(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define PHYS_WARN(...)                                                         \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::warn, __VA_ARGS__)
#else
#define PHYS_WARN(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define PHYS_ERROR(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::err, __VA_ARGS__)
#else
#define PHYS_ERROR(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define PHYS_CRITICAL(...)                                                     \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::critical, __VA_ARGS__)
#else
#define PHYS_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#define PHYS_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, \
                      spdlog::level::critical,                                 \
                      "Assertion failed: " __VA_ARGS__);                       \
    std::abort();                                                              \
  }
#else
#define PHYS_ASSERT(cond, ...) (void)0
#endif

namespace phys {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace phys

#pragma once

#include <spdlog/spdlog.h>

#ifndef NET_LOG_LEVEL
#define NET_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define NET_TRACE(...)                                                         \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::trace, __VA_ARGS__)
#else
#define NET_TRACE(...) (void)0
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define NET_DEBUG(...)                                                         \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::debug, __VA_ARGS__)
#else
#define NET_DEBUG(...) (void)0
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define NET_INFO(...)                                                          \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::info, __VA_ARGS__)
#else
#define NET_INFO(...) (void)0
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define NET_WARN(...)                                                          \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::warn, __VA_ARGS__)
#else
#define NET_WARN(...) (void)0
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define NET_ERROR(...)                                                         \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::err, __VA_ARGS__)
#else
#define NET_ERROR(...) (void)0
#endif

#if NET_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define NET_CRITICAL(...)                                                      \
  NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::critical, __VA_ARGS__)
#else
#define NET_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#define NET_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NET::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},  \
                     spdlog::level::critical,                                  \
                     "Assertion failed: " __VA_ARGS__);                        \
    std::abort();                                                              \
  }
#else
#define NET_ASSERT(cond, ...) (void)0
#endif

namespace NET {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace NET

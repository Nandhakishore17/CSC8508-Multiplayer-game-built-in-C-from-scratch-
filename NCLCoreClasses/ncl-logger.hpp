#pragma once

#include <spdlog/spdlog.h>

#ifndef NCL_LOG_LEVEL
#define NCL_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define NCL_TRACE(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::trace, __VA_ARGS__)
#else
#define NCL_TRACE(...) (void)0
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define NCL_DEBUG(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::debug, __VA_ARGS__)
#else
#define NCL_DEBUG(...) (void)0
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define NCL_INFO(...)                                                          \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::info, __VA_ARGS__)
#else
#define NCL_INFO(...) (void)0
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define NCL_WARN(...)                                                          \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::warn, __VA_ARGS__)
#else
#define NCL_WARN(...) (void)0
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define NCL_ERROR(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::err, __VA_ARGS__)
#else
#define NCL_ERROR(...) (void)0
#endif

#if NCL_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define NCL_CRITICAL(...)                                                      \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::critical, __VA_ARGS__)
#else
#define NCL_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#define NCL_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},  \
                     spdlog::level::critical,                                  \
                     "Assertion failed: " __VA_ARGS__);                        \
    std::abort();                                                              \
  }
#else
#define NCL_ASSERT(cond, ...) (void)0
#endif

namespace NCL {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace NCL


#pragma once

#include <spdlog/spdlog.h>

#ifndef GLTF_LOG_LEVEL
#define GLTF_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define GLTF_TRACE(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::trace, __VA_ARGS__)
#else
#define GLTF_TRACE(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define GLTF_DEBUG(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::debug, __VA_ARGS__)
#else
#define GLTF_DEBUG(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define GLTF_INFO(...)                                                         \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::info, __VA_ARGS__)
#else
#define GLTF_INFO(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define GLTF_WARN(...)                                                         \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::warn, __VA_ARGS__)
#else
#define GLTF_WARN(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define GLTF_ERROR(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::err, __VA_ARGS__)
#else
#define GLTF_ERROR(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define GLTF_CRITICAL(...)                                                     \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::critical, __VA_ARGS__)
#else
#define GLTF_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#define GLTF_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, \
                      spdlog::level::critical,                                 \
                      "Assertion failed: " __VA_ARGS__);                       \
    std::abort();                                                              \
  }
#else
#define GLTF_ASSERT(cond, ...) (void)0
#endif

namespace gltf {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace gltf

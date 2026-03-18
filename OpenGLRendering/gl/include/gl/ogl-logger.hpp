#pragma once

#include <spdlog/spdlog.h>

#ifndef RENDERER_LOG_LEVEL
#define RENDERER_LOG_LEVEL SPDLOG_ACTIVE_LEVEL
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_TRACE
#define OGL_TRACE(...)                                                         \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::trace, __VA_ARGS__)
#else
#define OGL_TRACE(...) (void)0;
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_DEBUG
#define OGL_DEBUG(...)                                                         \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::debug, __VA_ARGS__)
#else
#define OGL_DEBUG(...) (void)0;
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_INFO
#define OGL_INFO(...)                                                          \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::info, __VA_ARGS__)
#else
#define OGL_INFO(...) (void)0;
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_WARN
#define OGL_WARN(...)                                                          \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::warn, __VA_ARGS__)
#else
#define OGL_WARN(...) (void)0;
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_ERROR
#define OGL_ERROR(...)                                                         \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::err, __VA_ARGS__)
#else
#define OGL_ERROR(...) (void)0;
#endif

#if RENDERER_LOG_LEVEL <= SPDLOG_LEVEL_CRITICAL
#define OGL_CRITICAL(...)                                                      \
  NCL::ogl::logger->log(                                                       \
      spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},                 \
      spdlog::level::critical, __VA_ARGS__)
#else
#define OGL_CRITICAL(...) (void)0;
#endif

#ifndef NDEBUG
#define OGL_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::ogl::logger->log(                                                     \
        spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},               \
        spdlog::level::critical, "Assertion failed: " __VA_ARGS__);            \
    std::abort();                                                              \
  }
#else
#define OGL_ASSERT(cond, ...) (void)0;
#endif

namespace NCL::ogl {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace NCL::ogl

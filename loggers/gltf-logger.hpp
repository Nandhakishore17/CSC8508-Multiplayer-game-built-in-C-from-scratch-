#pragma once

#include "defs.hpp"

#ifndef _PS5
#include <spdlog/spdlog.h>
#else
#include "outHelper.hpp"
#endif

#ifndef GLTF_LOG_LEVEL
#define GLTF_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_TRACE
#ifdef _PS5
#define GLTF_TRACE(...)                                                        \
  NCL::utils::log("GLTF", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_TRACE(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::trace, __VA_ARGS__)
#endif
#else
#define GLTF_TRACE(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifdef _PS5
#define GLTF_DEBUG(...)                                                        \
  NCL::utils::log("GLTF", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_DEBUG(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::debug, __VA_ARGS__)
#endif
#else
#define GLTF_DEBUG(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_INFO
#ifdef _PS5
#define GLTF_INFO(...)                                                         \
  NCL::utils::log("GLTF", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_INFO(...)                                                         \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::info, __VA_ARGS__)
#endif
#else
#define GLTF_INFO(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_WARN
#ifdef _PS5
#define GLTF_WARN(...)                                                         \
  NCL::utils::log("GLTF", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_WARN(...)                                                         \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::warn, __VA_ARGS__)
#endif
#else
#define GLTF_WARN(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifdef _PS5
#define GLTF_ERROR(...)                                                        \
  NCL::utils::log("GLTF", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_ERROR(...)                                                        \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::err, __VA_ARGS__)
#endif
#else
#define GLTF_ERROR(...) (void)0
#endif

#if GLTF_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#ifdef _PS5
#define GLTF_CRITICAL(...)                                                     \
  NCL::utils::log("GLTF", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define GLTF_CRITICAL(...)                                                     \
  gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::critical, __VA_ARGS__)
#endif
#else
#define GLTF_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#ifdef _PS5
#define GLTF_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    NCL::utils::log("GLTF", "C", __FILE__, __LINE__,                           \
                    "Assertion Failed: ", __VA_ARGS__);                        \
    std::abort();                                                              \
  }

#else
#define GLTF_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    gltf::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, \
                      spdlog::level::critical,                                 \
                      "Assertion failed: " __VA_ARGS__);                       \
    std::abort();                                                              \
  }
#endif
#else
#define GLTF_ASSERT(cond, ...) (void)0;
#endif

#ifndef _PS5
namespace gltf {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace gltf
#endif

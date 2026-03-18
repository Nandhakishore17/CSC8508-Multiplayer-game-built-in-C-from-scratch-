#pragma once

#include "defs.hpp"

#ifndef _PS5
#include <spdlog/spdlog.h>
#else
#include "outHelper.hpp"
#endif

#ifndef PHYS_LOG_LEVEL
#define PHYS_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_TRACE
#ifdef _PS5
#define PHYS_TRACE(...)                                                        \
  NCL::utils::log("PHYS", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_TRACE(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::trace, __VA_ARGS__)
#endif
#else
#define PHYS_TRACE(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifdef _PS5
#define PHYS_DEBUG(...)                                                        \
  NCL::utils::log("PHYS", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_DEBUG(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::debug, __VA_ARGS__)
#endif
#else
#define PHYS_DEBUG(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_INFO
#ifdef _PS5
#define PHYS_INFO(...)                                                         \
  NCL::utils::log("PHYS", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_INFO(...)                                                         \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::info, __VA_ARGS__)
#endif
#else
#define PHYS_INFO(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_WARN
#ifdef _PS5
#define PHYS_WARN(...)                                                         \
  NCL::utils::log("PHYS", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_WARN(...)                                                         \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::warn, __VA_ARGS__)
#endif
#else
#define PHYS_WARN(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifdef _PS5
#define PHYS_ERROR(...)                                                        \
  NCL::utils::log("PHYS", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_ERROR(...)                                                        \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::err, __VA_ARGS__)
#endif
#else
#define PHYS_ERROR(...) (void)0
#endif

#if PHYS_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#ifdef _PS5
#define PHYS_CRITICAL(...)                                                     \
  NCL::utils::log("PHYS", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PHYS_CRITICAL(...)                                                     \
  phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},   \
                    spdlog::level::critical, __VA_ARGS__)
#endif
#else
#define PHYS_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#ifdef _PS5
#define PHYS_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    NCL::utils::log("PHYS", "C", __FILE__, __LINE__,                           \
                    "Assertion Failed: ", __VA_ARGS__);                        \
    std::abort();                                                              \
  }

#else
#define PHYS_ASSERT(cond, ...)                                                 \
  if (!(cond)) {                                                               \
    phys::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION}, \
                      spdlog::level::critical,                                 \
                      "Assertion failed: " __VA_ARGS__);                       \
    std::abort();                                                              \
  }
#endif
#else
#define PHYS_ASSERT(cond, ...) (void)0;
#endif

#ifndef _PS5
namespace phys {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace phys
#endif

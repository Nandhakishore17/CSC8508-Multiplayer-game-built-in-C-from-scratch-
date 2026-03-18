#pragma once

#include "defs.hpp"

#ifndef _PS5
#include <spdlog/spdlog.h>
#else
#include "outHelper.hpp"
#endif

#ifndef ECS_LOG_LEVEL
#define ECS_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_TRACE
#ifdef _PS5
#define ECS_TRACE(...)                                                         \
  NCL::utils::log("ECS", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_TRACE(...)                                                         \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::trace, __VA_ARGS__)
#endif
#else
#define ECS_TRACE(...) (void)0
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifdef _PS5
#define ECS_DEBUG(...)                                                         \
  NCL::utils::log("ECS", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_DEBUG(...)                                                         \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::debug, __VA_ARGS__)
#endif
#else
#define ECS_DEBUG(...) (void)0
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_INFO
#ifdef _PS5
#define ECS_INFO(...)                                                          \
  NCL::utils::log("ECS", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_INFO(...)                                                          \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::info, __VA_ARGS__)
#endif
#else
#define ECS_INFO(...) (void)0
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_WARN
#ifdef _PS5
#define ECS_WARN(...)                                                          \
  NCL::utils::log("ECS", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_WARN(...)                                                          \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::warn, __VA_ARGS__)
#endif
#else
#define ECS_WARN(...) (void)0
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifdef _PS5
#define ECS_ERROR(...)                                                         \
  NCL::utils::log("ECS", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_ERROR(...)                                                         \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::err, __VA_ARGS__)
#endif
#else
#define ECS_ERROR(...) (void)0
#endif

#if ECS_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#ifdef _PS5
#define ECS_CRITICAL(...)                                                      \
  NCL::utils::log("ECS", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define ECS_CRITICAL(...)                                                      \
  ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::critical, __VA_ARGS__)
#endif
#else
#define ECS_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#ifdef _PS5
#define ECS_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::utils::log("ECS", "C", __FILE__, __LINE__,                            \
                    "Assertion Failed: ", __VA_ARGS__);                        \
    std::abort();                                                              \
  }

#else
#define ECS_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    ecs::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},  \
                     spdlog::level::critical,                                  \
                     "Assertion failed: " __VA_ARGS__);                        \
    std::abort();                                                              \
  }
#endif
#else
#define ECS_ASSERT(cond, ...) (void)0;
#endif

#ifndef _PS5
namespace ecs {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace ecs
#endif

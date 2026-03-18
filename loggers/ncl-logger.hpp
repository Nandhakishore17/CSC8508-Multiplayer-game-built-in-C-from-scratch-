#pragma once

#ifndef _PS5
#include <spdlog/spdlog.h>
#else
#include "outHelper.hpp"
#endif

#ifndef NCL_LOG_LEVEL
#define NCL_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_TRACE
#ifdef _PS5
#define NCL_TRACE(...)                                                         \
  NCL::utils::log("NCL", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_TRACE(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::trace, __VA_ARGS__)
#endif
#else
#define NCL_TRACE(...) (void)0
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifdef _PS5
#define NCL_DEBUG(...)                                                         \
  NCL::utils::log("NCL", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_DEBUG(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::debug, __VA_ARGS__)
#endif
#else
#define NCL_DEBUG(...) (void)0
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_INFO
#ifdef _PS5
#define NCL_INFO(...)                                                          \
  NCL::utils::log("NCL", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_INFO(...)                                                          \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::info, __VA_ARGS__)
#endif
#else
#define NCL_INFO(...) (void)0
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_WARN
#ifdef _PS5
#define NCL_WARN(...)                                                          \
  NCL::utils::log("NCL", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_WARN(...)                                                          \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::warn, __VA_ARGS__)
#endif
#else
#define NCL_WARN(...) (void)0
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifdef _PS5
#define NCL_ERROR(...)                                                         \
  NCL::utils::log("NCL", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_ERROR(...)                                                         \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::err, __VA_ARGS__)
#endif
#else
#define NCL_ERROR(...) (void)0
#endif

#if NCL_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#ifdef _PS5
#define NCL_CRITICAL(...)                                                      \
  NCL::utils::log("NCL", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NCL_CRITICAL(...)                                                      \
  NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::critical, __VA_ARGS__)
#endif
#else
#define NCL_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#ifdef _PS5
#define NCL_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::utils::log("NCL", "C", __FILE__, __LINE__,                            \
                    "Assertion Failed: ", __VA_ARGS__);                        \
    std::abort();                                                              \
  }

#else
#define NCL_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},  \
                     spdlog::level::critical,                                  \
                     "Assertion failed: " __VA_ARGS__);                        \
    std::abort();                                                              \
  }
#endif
#else
#define NCL_ASSERT(cond, ...) (void)0;
#endif

#ifndef _PS5
namespace NCL {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace NCL
#endif

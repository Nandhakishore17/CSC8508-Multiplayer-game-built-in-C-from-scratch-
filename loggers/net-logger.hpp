#pragma once

#include "defs.hpp"

#ifndef _PS5
#include <spdlog/spdlog.h>
#else
#include "outHelper.hpp"
#endif

#ifndef NET_LOG_LEVEL
#define NET_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_TRACE
#ifdef _PS5
#define NET_TRACE(...)                                                         \
  NCL::utils::log("NET", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_TRACE(...)                                                         \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::trace, __VA_ARGS__)
#endif
#else
#define NET_TRACE(...) (void)0
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifdef _PS5
#define NET_DEBUG(...)                                                         \
  NCL::utils::log("NET", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_DEBUG(...)                                                         \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::debug, __VA_ARGS__)
#endif
#else
#define NET_DEBUG(...) (void)0
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_INFO
#ifdef _PS5
#define NET_INFO(...)                                                          \
  NCL::utils::log("NET", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_INFO(...)                                                          \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::info, __VA_ARGS__)
#endif
#else
#define NET_INFO(...) (void)0
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_WARN
#ifdef _PS5
#define NET_WARN(...)                                                          \
  NCL::utils::log("NET", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_WARN(...)                                                          \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::warn, __VA_ARGS__)
#endif
#else
#define NET_WARN(...) (void)0
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifdef _PS5
#define NET_ERROR(...)                                                         \
  NCL::utils::log("NET", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_ERROR(...)                                                         \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::err, __VA_ARGS__)
#endif
#else
#define NET_ERROR(...) (void)0
#endif

#if NET_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#ifdef _PS5
#define NET_CRITICAL(...)                                                      \
  NCL::utils::log("NET", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define NET_CRITICAL(...)                                                      \
  net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},    \
                   spdlog::level::critical, __VA_ARGS__)
#endif
#else
#define NET_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
#ifdef _PS5
#define NET_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    NCL::utils::log("NET", "C", __FILE__, __LINE__,                            \
                    "Assertion Failed: ", __VA_ARGS__);                        \
    std::abort();                                                              \
  }

#else
#define NET_ASSERT(cond, ...)                                                  \
  if (!(cond)) {                                                               \
    net::logger->log(spdlog::source_loc{__FILE__, __LINE__, SPDLOG_FUNCTION},  \
                     spdlog::level::critical,                                  \
                     "Assertion failed: " __VA_ARGS__);                        \
    std::abort();                                                              \
  }
#endif
#else
#define NET_ASSERT(cond, ...) (void)0;
#endif

#ifndef _PS5
namespace net {
  extern const std::shared_ptr<spdlog::logger> logger;
} // namespace net
#endif

#pragma once

#include "outHelper.hpp"
#include <agc/util.h>

#ifndef PS5_LOG_LEVEL
#define PS5_LOG_LEVEL ACTIVE_LOG_LEVEL
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_TRACE
#define PS5_TRACE(...)                                                         \
  NCL::utils::log("PS5", "T", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_TRACE(...) (void)0
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_DEBUG
#define PS5_DEBUG(...)                                                         \
  NCL::utils::log("PS5", "D", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_DEBUG(...) (void)0
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_INFO
#define PS5_INFO(...)                                                          \
  NCL::utils::log("PS5", "I", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_INFO(...) (void)0
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_WARN
#define PS5_WARN(...)                                                          \
  NCL::utils::log("PS5", "W", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_WARN(...) (void)0
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_ERROR
#define PS5_ERROR(...)                                                         \
  NCL::utils::log("PS5", "E", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_ERROR(...) (void)0
#endif

#if PS5_LOG_LEVEL <= LOG_LEVEL_CRITICAL
#define PS5_CRITICAL(...)                                                      \
  NCL::utils::log("PS5", "C", __FILE__, __LINE__, __VA_ARGS__)
#else
#define PS5_CRITICAL(...) (void)0
#endif

#ifndef NDEBUG
static bool enable = true;
#define PS5_ASSERT(cond, ...) SCE_AGC_ASSERT_MSG(cond, __VA_ARGS__)
#else
#define PS5_ASSERT(cond, ...) (void)0
#endif
#pragma once

#include <iostream>

namespace NCL::utils {
  template <typename... Args> inline void outHelper(Args... args) {
    (std::cout << ... << args);
  }

  template <typename... Args>
  inline void log(const char* name, const char* level, const char* file,
                  int line, Args... args) {
    std::cout << "[" << name << "] [" << level << "][" << file << ":" << line
              << "] ";
    outHelper(args...);
  }
} // namespace NCL::utils
#pragma once

#include <iostream>

namespace NCL {
  namespace utils {
    static bool enabled = true;

    template <typename... Args>
    inline void log(const char* name, const char* level, const char* file,
                    int line, Args... args) {
      std::cout << "[" << name << "] " << "[" << level << "]: ";
      (std::cout << ... << args);
      std::cout << std::endl;
    }
  } // namespace utils
} // namespace NCL
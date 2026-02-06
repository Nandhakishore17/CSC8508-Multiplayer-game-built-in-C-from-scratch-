#pragma once

#include <string>

namespace components {
  struct Name {
    std::string name;

    operator std::string() { return name; }

    std::string* operator->() { return &name; }

    std::string& operator*() { return name; }
  };
} // namespace components

#pragma once

#include <variant>

namespace NCL::Maths {
  template <typename T> struct WrappedPrimative {
    T value;

    WrappedPrimative() = default;
    WrappedPrimative(T value) : value(value) {}
    operator T() const { return value; }
    WrappedPrimative& operator=(T newValue) {
      value = newValue;
      return *this;
    }

    WrappedPrimative operator+(T other) const {
      return WrappedPrimative(value + other.value);
    }

    WrappedPrimative operator-(T other) const {
      return WrappedPrimative(value - other.value);
    }

    WrappedPrimative operator*(T other) const {
      return WrappedPrimative(value * other.value);
    }

    WrappedPrimative operator/(T other) const {
      return WrappedPrimative(value / other.value);
    }

    WrappedPrimative& operator+=(T other) {
      value += other.value;
      return *this;
    }

    WrappedPrimative& operator-=(T other) {
      value -= other.value;
      return *this;
    }

    WrappedPrimative& operator*=(T other) {
      value *= other.value;
      return *this;
    }
    WrappedPrimative& operator/=(T other) {
      value /= other.value;
      return *this;
    }

    WrappedPrimative operator-() const { return WrappedPrimative(-value); }

    WrappedPrimative& operator++()
      requires(std::is_integral_v<T>)
    {
      ++value;
      return *this;
    }

    WrappedPrimative operator++(int)
      requires(std::is_integral_v<T>)
    {
      WrappedPrimative temp = *this;
      ++value;
      return temp;
    }
  };

  template <typename T> struct Pixel : public WrappedPrimative<T> {
    using WrappedPrimative<T>::WrappedPrimative;

    Pixel() = default;
    Pixel(T value) : WrappedPrimative<T>(value) {}
  };

  template <typename T> struct Proportion : public WrappedPrimative<T> {
    using WrappedPrimative<T>::WrappedPrimative;

    Proportion() = default;
    Proportion(T value) : WrappedPrimative<T>(value) {}
  };

  template <typename T> using Size = std::variant<Pixel<T>, Proportion<T>>;

  template <typename S> struct Size2D {
    Size<S> x;
    Size<S> y;
  };

  template <typename S, typename O = S> struct Rect2D {
    Size2D<S> size;
    Size2D<O> offset;
  };
} // namespace NCL::Maths

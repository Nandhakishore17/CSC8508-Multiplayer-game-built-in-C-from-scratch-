#pragma once

#include <type_traits>

template <typename T> struct Bitflag {
  using Underlying = std::underlying_type_t<T>;
  constexpr inline Bitflag() : flags(0) {}
  constexpr inline Bitflag(T flag) : flags(static_cast<Underlying>(flag)) {}
  constexpr explicit inline Bitflag(Underlying flag) : flags(flag) {}

  constexpr static inline Bitflag<T> none() { return Bitflag<T>(0); }

  constexpr inline Bitflag<T>& operator|=(T flag) {
    flags |= static_cast<Underlying>(flag);
    return *this;
  }

  constexpr inline Bitflag<T>& operator&=(T flag) {
    flags &= static_cast<Underlying>(flag);
    return *this;
  }

  constexpr inline Bitflag<T>& operator^=(T flag) {
    flags ^= static_cast<Underlying>(flag);
    return *this;
  }

  constexpr inline Bitflag<T>& operator|=(Bitflag<T> other) {
    flags |= other.flags;
    return *this;
  }

  constexpr inline Bitflag<T>& operator&=(Bitflag<T> other) {
    flags &= other.flags;
    return *this;
  }

  constexpr inline Bitflag<T>& operator^=(Bitflag<T> other) {
    flags ^= other.flags;
    return *this;
  }

  constexpr inline bool operator!() const { return flags == 0; }

  [[nodiscard]] constexpr inline bool any() const { return flags != 0; }

  constexpr inline operator Underlying() const { return flags; }
  constexpr inline operator T() const { return static_cast<T>(flags); }

  constexpr inline T as_enum() const { return static_cast<T>(flags); }

  constexpr inline Underlying as_underlying() const { return flags; }

  constexpr bool inline operator==(Bitflag<T> other) const {
    return flags == other.flags;
  }
  constexpr bool inline operator!=(Bitflag<T> other) const {
    return flags != other.flags;
  }

  constexpr inline Bitflag<T> operator~() const { return Bitflag<T>(~flags); }

  constexpr inline Bitflag& set(T flag) {
    flags |= static_cast<Underlying>(flag);
    return *this;
  }

  constexpr inline bool has(T flag) const {
    return (flags & static_cast<Underlying>(flag)) != 0;
  }

  constexpr inline Bitflag& clear(T flag) {
    flags &= ~static_cast<Underlying>(flag);
    return *this;
  }

  Underlying flags;
};

template <typename T>
constexpr inline Bitflag<T> operator|(Bitflag<T> lhs, T rhs) {
  lhs |= rhs;
  return lhs;
}
template <typename T>
constexpr inline Bitflag<T> operator&(Bitflag<T> lhs, T rhs) {
  lhs &= rhs;
  return lhs;
}

template <typename T>
constexpr inline Bitflag<T> operator^(Bitflag<T> lhs, T rhs) {
  lhs ^= rhs;
  return lhs;
}

// NOLINTBEGIN(cppcoreguidelines-macro-usage, bugprone-macro-parentheses)
#ifdef MSVC
#pragma warning(push)
#pragma warning(disable : 26812)
#endif
#define DEFINE_BITFLAG_ENUM_OPERATORS(EnumType)                                \
  constexpr inline Bitflag<EnumType> operator|(EnumType lhs, EnumType rhs) {   \
    return Bitflag<EnumType>(lhs) | rhs;                                       \
  }                                                                            \
                                                                               \
  constexpr inline Bitflag<EnumType> operator&(EnumType lhs, EnumType rhs) {   \
    return Bitflag<EnumType>(lhs) & rhs;                                       \
  }                                                                            \
                                                                               \
  constexpr inline Bitflag<EnumType> operator^(EnumType lhs, EnumType rhs) {   \
    return Bitflag<EnumType>(lhs) ^ rhs;                                       \
  }
#ifdef MSVC
#pragma warning(pop)
#endif
// NOLINTEND(cppcoreguidelines-macro-usage, bugprone-macro-parentheses)

#pragma once

#include <bit>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <span>

namespace mavsentinel {

template <std::integral T> constexpr T from_little_endian(T value) noexcept {
  if constexpr (std::endian::native == std::endian::big) {
    return std::byteswap(value);
  } else {
    return value;
  }
}

template <std::integral T>
T read_le(std::span<const std::uint8_t, sizeof(T)> bytes) noexcept {
  T value{};
  std::memcpy(&value, bytes.data(), sizeof(T));
  return from_little_endian(value);
}

template <std::integral T> constexpr T from_big_endian(T value) noexcept {
  if constexpr (std::endian::native == std::endian::little) {
    return std::byteswap(value);
  } else {
    return value;
  }
}

template <std::integral T>
T read_be(std::span<const std::uint8_t, sizeof(T)> bytes) noexcept {
  T value{};
  std::memcpy(&value, bytes.data(), sizeof(T));
  return from_big_endian(value);
}

inline float read_le_float(std::span<const std::uint8_t, 4> bytes) noexcept {
  return std::bit_cast<float>(read_le<std::uint32_t>(bytes));
}

} // namespace mavsentinel

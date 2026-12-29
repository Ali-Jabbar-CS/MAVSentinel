#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace mavsentinel {

inline constexpr std::uint8_t kMavlinkV2Magic = 0xfd;
inline constexpr std::size_t kHeaderSize = 10;
inline constexpr std::size_t kChecksumSize = 2;
inline constexpr std::size_t kSignatureSize = 13;
inline constexpr std::uint8_t kIncompatFlagSigned = 0x01;

struct Frame {
  std::uint8_t incompat_flags{};
  std::uint8_t compat_flags{};
  std::uint8_t seq{};
  std::uint8_t sysid{};
  std::uint8_t compid{};
  std::uint32_t msgid{};
  std::vector<std::uint8_t> payload;
  std::uint16_t checksum{};
  bool crc_verified{};

  bool is_signed() const noexcept {
    return (incompat_flags & kIncompatFlagSigned) != 0;
  }
};

class FrameParser {
public:
  std::vector<Frame> feed(std::span<const std::uint8_t> bytes);
  std::size_t bytes_discarded() const noexcept { return bytes_discarded_; };
  std::size_t crc_errors() const noexcept { return crc_errors_; }

private:
  std::vector<std::uint8_t> buffer_;
  std::size_t bytes_discarded_ = 0;
  std::size_t crc_errors_ = 0;
};

} // namespace mavsentinel

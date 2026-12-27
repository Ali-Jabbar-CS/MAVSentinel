#include <mavsentinel/endian.hpp>
#include <mavsentinel/frame.hpp>

#include <algorithm>
#include <iterator>

namespace mavsentinel {
namespace {

std::size_t total_frame_size(std::span<const std::uint8_t> header) {
  const std::size_t payload_len = header[1];
  const bool is_signed = (header[2] & kIncompatFlagSigned) != 0;
  return kHeaderSize + payload_len + kChecksumSize +
         (is_signed ? kSignatureSize : 0);
}

Frame decode_frame(std::span<const std::uint8_t> bytes) {
  const std::size_t payload_len = bytes[1];
  const auto payload = bytes.subspan(kHeaderSize, payload_len);
  return Frame{
      .incompat_flags = bytes[2],
      .compat_flags = bytes[3],
      .seq = bytes[4],
      .sysid = bytes[5],
      .compid = bytes[6],
      .msgid = std::uint32_t{bytes[7]} | (std::uint32_t{bytes[8]} << 8) |
               (std::uint32_t{bytes[9]} << 16),
      .payload = {payload.begin(), payload.end()},
      .checksum = read_le<std::uint16_t>(
          bytes.subspan(kHeaderSize + payload_len).first<kChecksumSize>()),
  };
}

} // namespace

std::vector<Frame> FrameParser::feed(std::span<const std::uint8_t> bytes) {
  buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
  std::vector<Frame> frames;

  while (true) {
    const auto position =
        std::find(buffer_.begin(), buffer_.end(), kMavlinkV2Magic);
    bytes_discarded_ +=
        static_cast<std::size_t>(std::distance(buffer_.begin(), position));
    buffer_.erase(buffer_.begin(), position);
    if (buffer_.size() < kHeaderSize) {
      break;
    }
    const std::size_t size = total_frame_size(buffer_);
    if (buffer_.size() < size) { // ← NEW: check 4
      break;
    }
    frames.push_back(decode_frame(std::span{buffer_}.first(size)));
    buffer_.erase(buffer_.begin(),
                  buffer_.begin() + static_cast<std::ptrdiff_t>(size));
  }

  return frames;
}

} // namespace mavsentinel

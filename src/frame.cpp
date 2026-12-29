#include <algorithm>
#include <iterator>
#include <mavsentinel/crc.hpp>
#include <mavsentinel/endian.hpp>
#include <mavsentinel/frame.hpp>

namespace mavsentinel {
namespace {

enum class CrcResult { Ok, Mismatch, UnknownMessage };

std::size_t total_frame_size(std::span<const std::uint8_t> header) {
  const std::size_t payload_len = header[1];
  const bool is_signed = (header[2] & kIncompatFlagSigned) != 0;
  return kHeaderSize + payload_len + kChecksumSize +
         (is_signed ? kSignatureSize : 0);
}

std::uint32_t read_msgid(std::span<const std::uint8_t> bytes) {
  return std::uint32_t{bytes[7]} | (std::uint32_t{bytes[8]} << 8) |
         (std::uint32_t{bytes[9]} << 16);
}

CrcResult check_crc(std::span<const std::uint8_t> frame) {
  const auto extra = crc_extra_for(read_msgid(frame));
  if (!extra) {
    return CrcResult::UnknownMessage;
  }
  const std::size_t payload_len = frame[1];
  const auto expected =
      frame_crc(frame.subspan(1, kHeaderSize - 1 + payload_len), *extra);
  const auto actual = read_le<std::uint16_t>(
      frame.subspan(kHeaderSize + payload_len).first<kChecksumSize>());
  return expected == actual ? CrcResult::Ok : CrcResult::Mismatch;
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
      .msgid = read_msgid(bytes),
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
    if (buffer_.size() < size) {
      break;
    }

    const auto frame_bytes = std::span{buffer_}.first(size);
    const CrcResult crc = check_crc(frame_bytes);

    if (crc == CrcResult::Mismatch) {
      ++crc_errors_;
      ++bytes_discarded_;
      buffer_.erase(buffer_.begin());
      continue;
    }

    Frame frame = decode_frame(frame_bytes);
    frame.crc_verified = (crc == CrcResult::Ok);
    frames.push_back(std::move(frame));
    buffer_.erase(buffer_.begin(),
                  buffer_.begin() + static_cast<std::ptrdiff_t>(size));
  }

  return frames;
}

} // namespace mavsentinel

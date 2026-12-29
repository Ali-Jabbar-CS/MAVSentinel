#include <mavsentinel/crc.hpp>

namespace mavsentinel {

std::uint16_t crc_accumulate(std::uint8_t byte, std::uint16_t crc) noexcept {
  std::uint8_t tmp = byte ^ static_cast<std::uint8_t>(crc & 0xff);
  tmp ^= static_cast<std::uint8_t>(tmp << 4);
  return static_cast<std::uint16_t>((crc >> 8) ^ (tmp << 8) ^ (tmp << 3) ^
                                    (tmp >> 4));
}

std::uint16_t frame_crc(std::span<const std::uint8_t> header_and_payload,
                        std::uint8_t crc_extra) noexcept {
  std::uint16_t crc = 0xffff;
  for (const std::uint8_t byte : header_and_payload) {
    crc = crc_accumulate(byte, crc);
  }
  return crc_accumulate(crc_extra, crc);
}

std::optional<std::uint8_t> crc_extra_for(std::uint32_t msgid) noexcept {
  switch (msgid) {
  case 0:
    return 50; // HEARTBEAT
  case 24:
    return 24; // GPS_RAW_INT
  case 30:
    return 39; // ATTITUDE
  case 31:
    return 246; // ATTITUDE_QUATERNION
  case 32:
    return 185; // LOCAL_POSITION_NED
  case 33:
    return 104; // GLOBAL_POSITION_INT
  case 36:
    return 222; // SERVO_OUTPUT_RAW
  case 74:
    return 20; // VFR_HUD
  case 83:
    return 22; // ATTITUDE_TARGET
  case 85:
    return 140; // POSITION_TARGET_LOCAL_NED
  default:
    return std::nullopt;
  }
}

} // namespace mavsentinel

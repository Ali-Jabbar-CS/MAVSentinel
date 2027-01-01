#include <mavsentinel/endian.hpp>
#include <mavsentinel/messages.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace mavsentinel {
namespace {

template <std::size_t N>
std::array<std::uint8_t, N> padded(const std::vector<std::uint8_t> &payload) {
  std::array<std::uint8_t, N> out{};
  std::copy_n(payload.begin(), std::min(payload.size(), N), out.begin());
  return out;
}

Heartbeat decode_heartbeat(const Frame &frame) {
  const auto p = padded<9>(frame.payload);
  const std::span b{p};
  return Heartbeat{
      .custom_mode = read_le<std::uint32_t>(b.subspan<0, 4>()),
      .type = b[4],
      .autopilot = b[5],
      .base_mode = b[6],
      .system_status = b[7],
      .mavlink_version = b[8],
  };
}

GpsRawInt decode_gps_raw_int(const Frame &frame) {
  const auto p = padded<30>(frame.payload);
  const std::span b{p};
  return GpsRawInt{
      .time_usec = read_le<std::uint64_t>(b.subspan<0, 8>()),
      .lat = read_le<std::int32_t>(b.subspan<8, 4>()),
      .lon = read_le<std::int32_t>(b.subspan<12, 4>()),
      .alt = read_le<std::int32_t>(b.subspan<16, 4>()),
      .eph = read_le<std::uint16_t>(b.subspan<20, 2>()),
      .epv = read_le<std::uint16_t>(b.subspan<22, 2>()),
      .vel = read_le<std::uint16_t>(b.subspan<24, 2>()),
      .cog = read_le<std::uint16_t>(b.subspan<26, 2>()),
      .fix_type = b[28],
      .satellites_visible = b[29],
  };
}

Attitude decode_attitude(const Frame &frame) {
  const auto p = padded<28>(frame.payload);
  const std::span b{p};
  return Attitude{
      .time_boot_ms = read_le<std::uint32_t>(b.subspan<0, 4>()),
      .roll = read_le_float(b.subspan<4, 4>()),
      .pitch = read_le_float(b.subspan<8, 4>()),
      .yaw = read_le_float(b.subspan<12, 4>()),
      .rollspeed = read_le_float(b.subspan<16, 4>()),
      .pitchspeed = read_le_float(b.subspan<20, 4>()),
      .yawspeed = read_le_float(b.subspan<24, 4>()),
  };
}

GlobalPositionInt decode_global_position_int(const Frame &frame) {
  const auto p = padded<28>(frame.payload);
  const std::span b{p};
  return GlobalPositionInt{
      .time_boot_ms = read_le<std::uint32_t>(b.subspan<0, 4>()),
      .lat = read_le<std::int32_t>(b.subspan<4, 4>()),
      .lon = read_le<std::int32_t>(b.subspan<8, 4>()),
      .alt = read_le<std::int32_t>(b.subspan<12, 4>()),
      .relative_alt = read_le<std::int32_t>(b.subspan<16, 4>()),
      .vx = read_le<std::int16_t>(b.subspan<20, 2>()),
      .vy = read_le<std::int16_t>(b.subspan<22, 2>()),
      .vz = read_le<std::int16_t>(b.subspan<24, 2>()),
      .hdg = read_le<std::uint16_t>(b.subspan<26, 2>()),
  };
}

VfrHud decode_vfr_hud(const Frame &frame) {
  const auto p = padded<20>(frame.payload);
  const std::span b{p};
  return VfrHud{
      .airspeed = read_le_float(b.subspan<0, 4>()),
      .groundspeed = read_le_float(b.subspan<4, 4>()),
      .alt = read_le_float(b.subspan<8, 4>()),
      .climb = read_le_float(b.subspan<12, 4>()),
      .heading = read_le<std::int16_t>(b.subspan<16, 2>()),
      .throttle = read_le<std::uint16_t>(b.subspan<18, 2>()),
  };
}

} // namespace

std::optional<Message> decode_message(const Frame &frame) {
  switch (frame.msgid) {
  case kMsgHeartbeat:
    return decode_heartbeat(frame);
  case kMsgGpsRawInt:
    return decode_gps_raw_int(frame);
  case kMsgAttitude:
    return decode_attitude(frame);
  case kMsgGlobalPositionInt:
    return decode_global_position_int(frame);
  case kMsgVfrHud:
    return decode_vfr_hud(frame);
  default:
    return std::nullopt;
  }
}

} // namespace mavsentinel

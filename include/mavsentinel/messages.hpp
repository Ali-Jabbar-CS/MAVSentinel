#pragma once

#include <mavsentinel/frame.hpp>

#include <cstdint>
#include <optional>
#include <variant>

namespace mavsentinel {

inline constexpr std::uint32_t kMsgHeartbeat = 0;
inline constexpr std::uint32_t kMsgAttitude = 30;
inline constexpr std::uint32_t kMsgGlobalPositionInt = 33;
inline constexpr std::uint32_t kMsgVfrHud = 74;

struct Heartbeat {
  std::uint32_t custom_mode{};
  std::uint8_t type{};
  std::uint8_t autopilot{};
  std::uint8_t base_mode{};
  std::uint8_t system_status{};
  std::uint8_t mavlink_version{};
};

struct Attitude {
  std::uint32_t time_boot_ms{};
  float roll{};
  float pitch{};
  float yaw{};
  float rollspeed{};
  float pitchspeed{};
  float yawspeed{};
};

struct GlobalPositionInt {
  std::uint32_t time_boot_ms{};
  std::int32_t lat{};
  std::int32_t lon{};
  std::int32_t alt{};
  std::int32_t relative_alt{};
  std::int16_t vx{};
  std::int16_t vy{};
  std::int16_t vz{};
  std::uint16_t hdg{};

  double lat_deg() const noexcept { return lat / 1e7; }
  double lon_deg() const noexcept { return lon / 1e7; }
  double alt_m() const noexcept { return alt / 1000.0; }
  double heading_deg() const noexcept { return hdg / 100.0; }
};

struct VfrHud {
  float airspeed{};
  float groundspeed{};
  float alt{};
  float climb{};
  std::int16_t heading{};
  std::uint16_t throttle{};
};

using Message = std::variant<Heartbeat, Attitude, GlobalPositionInt, VfrHud>;

std::optional<Message> decode_message(const Frame &frame);

} // namespace mavsentinel

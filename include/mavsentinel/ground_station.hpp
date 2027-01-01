#pragma once

#include <mavsentinel/frame.hpp>
#include <mavsentinel/gps_monitor.hpp>
#include <mavsentinel/link_health.hpp>
#include <mavsentinel/link_monitor.hpp>
#include <mavsentinel/messages.hpp>

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>
#include <string>

namespace mavsentinel {

enum class AlertKind {
  PositionJump,
  RawGpsMismatch,
  UnknownVehicle,
  SequenceAnomaly
};

struct Alert {
  std::uint64_t count = 0;
  std::uint64_t last_us = 0;
  std::string detail;
};

struct TrackPoint {
  double lat_deg{};
  double lon_deg{};
  double alt_m{};
};

struct Vehicle {
  std::optional<Heartbeat> heartbeat;
  std::optional<Attitude> attitude;
  std::optional<GlobalPositionInt> position;
  std::optional<TrackPoint> home;
  std::deque<TrackPoint> trail;
};

struct RejectedPosition {
  TrackPoint point;
  double distance_m{};
  std::uint64_t time_us{};
};

class GroundStation {
public:
  explicit GroundStation(std::uint8_t my_sysid = 1) noexcept
      : my_sysid_(my_sysid) {}

  void ingest(std::span<const std::uint8_t> datagram, std::uint64_t now_us);
  void tick(std::uint64_t now_us) { health_.update(now_us); }
  bool alert_active(AlertKind kind, std::uint64_t now_us) const;

  const Vehicle &vehicle() const noexcept { return vehicle_; }
  const LinkMonitor &link() const noexcept { return link_; }
  const LinkHealth &health() const noexcept { return health_; }
  const std::map<AlertKind, Alert> &alerts() const noexcept { return alerts_; }
  const std::optional<RejectedPosition> &rejected() const noexcept {
    return rejected_;
  }

private:
  void handle(const Frame &frame, std::uint64_t now_us);
  void handle_position(const GlobalPositionInt &position, bool link_trusted,
                       std::uint64_t now_us);
  void handle_raw_gps(const GpsRawInt &raw, std::uint64_t now_us);
  void raise(AlertKind kind, std::uint64_t now_us, std::string detail);

  std::uint8_t my_sysid_;
  LinkMonitor link_;
  LinkHealth health_;
  GpsMonitor gps_;
  Vehicle vehicle_;
  std::map<AlertKind, Alert> alerts_;
  std::optional<RejectedPosition> rejected_;
  std::uint64_t last_trail_us_ = 0;
};

const char *to_string(AlertKind kind) noexcept;

} // namespace mavsentinel

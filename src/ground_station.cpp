#include <mavsentinel/ground_station.hpp>

#include <cstddef>
#include <format>
#include <utility>
#include <variant>

namespace mavsentinel {
namespace {

constexpr std::uint64_t kAlertHoldUs = 3'000'000;
constexpr std::uint64_t kTrailIntervalUs = 100'000;
constexpr std::size_t kMaxTrailPoints = 3'000;

} // namespace

void GroundStation::ingest(std::span<const std::uint8_t> datagram,
                           std::uint64_t now_us) {
  FrameParser parser;
  for (const auto &frame : parser.feed(datagram)) {
    handle(frame, now_us);
  }
}

void GroundStation::handle(const Frame &frame, std::uint64_t now_us) {
  const Observation link = link_.observe(frame, now_us);

  if (frame.sysid != my_sysid_) {
    raise(AlertKind::UnknownVehicle, now_us,
          std::format("sysid {} is not your drone", frame.sysid));
    return;
  }
  if (link.accepted()) {
    health_.record(link.lost, now_us);
  }
  for (int i = 0; i < link.injected; ++i) {
    raise(AlertKind::SequenceAnomaly, now_us,
          "frames outside the drone's sequence");
  }

  const auto message = decode_message(frame);
  if (!message) {
    return;
  }

  if (const auto *position = std::get_if<GlobalPositionInt>(&*message)) {
    handle_position(*position, link.trusted(), now_us);
  } else if (const auto *raw = std::get_if<GpsRawInt>(&*message)) {
    handle_raw_gps(*raw, now_us);
  } else if (!link.trusted()) {
    return;
  } else if (const auto *heartbeat = std::get_if<Heartbeat>(&*message)) {
    vehicle_.heartbeat = *heartbeat;
  } else if (const auto *attitude = std::get_if<Attitude>(&*message)) {
    vehicle_.attitude = *attitude;
  }
}

void GroundStation::handle_position(const GlobalPositionInt &position,
                                    bool link_trusted, std::uint64_t now_us) {
  const TrackPoint point{position.lat_deg(), position.lon_deg(),
                         position.alt_m()};
  const GpsObservation gps = gps_.observe_estimate(position, now_us);

  if (!gps.trusted()) {
    raise(AlertKind::PositionJump, now_us,
          std::format("{:.0f} m jump, limit {:.0f} m", gps.distance_m,
                      gps.limit_m));
    rejected_ = RejectedPosition{point, gps.distance_m, now_us};
    return;
  }
  if (!link_trusted) {
    return;
  }

  vehicle_.position = position;
  if (!vehicle_.home) {
    vehicle_.home = point;
  }
  if (vehicle_.trail.empty() || now_us - last_trail_us_ >= kTrailIntervalUs) {
    vehicle_.trail.push_back(point);
    last_trail_us_ = now_us;
  }
  if (vehicle_.trail.size() > kMaxTrailPoints) {
    vehicle_.trail.pop_front();
  }
}

void GroundStation::handle_raw_gps(const GpsRawInt &raw, std::uint64_t now_us) {
  const GpsObservation gps = gps_.observe_raw(raw, now_us);
  if (gps.event != GpsEvent::SourceMismatch) {
    return;
  }
  const TrackPoint point{raw.lat_deg(), raw.lon_deg(), raw.alt / 1000.0};
  raise(AlertKind::RawGpsMismatch, now_us,
        std::format("raw GPS is {:.0f} m from estimate", gps.distance_m));
  rejected_ = RejectedPosition{point, gps.distance_m, now_us};
}

void GroundStation::raise(AlertKind kind, std::uint64_t now_us,
                          std::string detail) {
  Alert &alert = alerts_[kind];
  ++alert.count;
  alert.last_us = now_us;
  alert.detail = std::move(detail);
}

bool GroundStation::alert_active(AlertKind kind, std::uint64_t now_us) const {
  const auto it = alerts_.find(kind);
  return it != alerts_.end() && now_us - it->second.last_us < kAlertHoldUs;
}

const char *to_string(AlertKind kind) noexcept {
  switch (kind) {
  case AlertKind::PositionJump:
    return "Position jump";
  case AlertKind::RawGpsMismatch:
    return "GPS mismatch";
  case AlertKind::UnknownVehicle:
    return "Unknown vehicle";
  case AlertKind::SequenceAnomaly:
    return "Sequence anomaly";
  }
  return "unknown";
}

} // namespace mavsentinel

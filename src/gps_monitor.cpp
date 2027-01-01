#include <mavsentinel/gps_monitor.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mavsentinel {
namespace {

constexpr double kMaxVehicleSpeedMps = 50.0;
constexpr double kEstimateMarginM = 5.0;
constexpr double kRawMarginM = 10.0;

double reachable_m(std::uint64_t from_us, std::uint64_t now_us) {
  if (now_us <= from_us) {
    return 0.0;
  }
  const double elapsed_s = static_cast<double>(now_us - from_us) / 1e6;
  return kMaxVehicleSpeedMps * elapsed_s;
}

} // namespace

double haversine_m(double lat1_deg, double lon1_deg, double lat2_deg,
                   double lon2_deg) noexcept {
  constexpr double kEarthRadiusM = 6'371'000.0;
  constexpr double kDegToRad = std::numbers::pi / 180.0;
  const double lat1 = lat1_deg * kDegToRad;
  const double lat2 = lat2_deg * kDegToRad;
  const double sin_dlat = std::sin((lat2 - lat1) / 2.0);
  const double sin_dlon = std::sin((lon2_deg - lon1_deg) * kDegToRad / 2.0);
  const double a = sin_dlat * sin_dlat +
                   std::cos(lat1) * std::cos(lat2) * sin_dlon * sin_dlon;
  return 2.0 * kEarthRadiusM * std::asin(std::sqrt(std::clamp(a, 0.0, 1.0)));
}

GpsObservation GpsMonitor::observe_estimate(const GlobalPositionInt &position,
                                            std::uint64_t now_us) {
  ++stats_.estimates;
  const Fix fix{position.lat_deg(), position.lon_deg(), now_us};

  if (!trusted_) {
    trusted_ = fix;
    return {GpsEvent::FirstFix, 0.0, 0.0};
  }

  const double distance = haversine_m(trusted_->lat_deg, trusted_->lon_deg,
                                      fix.lat_deg, fix.lon_deg);
  const double limit =
      kEstimateMarginM + reachable_m(trusted_->time_us, now_us);

  if (distance <= limit) {
    trusted_ = fix;
    return {GpsEvent::Consistent, distance, limit};
  }

  ++stats_.impossible_jumps;
  return {GpsEvent::ImpossibleJump, distance, limit};
}

GpsObservation GpsMonitor::observe_raw(const GpsRawInt &raw,
                                       std::uint64_t now_us) {
  ++stats_.raw_fixes;
  if (!trusted_ || !raw.has_3d_fix()) {
    return {GpsEvent::NoReference, 0.0, 0.0};
  }

  const double distance = haversine_m(trusted_->lat_deg, trusted_->lon_deg,
                                      raw.lat_deg(), raw.lon_deg());
  const double limit = kRawMarginM + reachable_m(trusted_->time_us, now_us);

  if (distance <= limit) {
    return {GpsEvent::Consistent, distance, limit};
  }

  ++stats_.source_mismatches;
  return {GpsEvent::SourceMismatch, distance, limit};
}

} // namespace mavsentinel

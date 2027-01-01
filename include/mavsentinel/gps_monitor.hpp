#pragma once

#include <mavsentinel/messages.hpp>

#include <cstdint>
#include <optional>

namespace mavsentinel {

enum class GpsEvent {
  FirstFix,
  Consistent,
  ImpossibleJump,
  SourceMismatch,
  NoReference
};

struct GpsObservation {
  GpsEvent event{};
  double distance_m{};
  double limit_m{};

  bool trusted() const noexcept {
    return event == GpsEvent::FirstFix || event == GpsEvent::Consistent;
  }
};

struct GpsStats {
  std::uint64_t estimates = 0;
  std::uint64_t raw_fixes = 0;
  std::uint64_t impossible_jumps = 0;
  std::uint64_t source_mismatches = 0;
};

class GpsMonitor {
public:
  GpsObservation observe_estimate(const GlobalPositionInt &position,
                                  std::uint64_t now_us);
  GpsObservation observe_raw(const GpsRawInt &raw, std::uint64_t now_us);
  const GpsStats &stats() const noexcept { return stats_; }

private:
  struct Fix {
    double lat_deg{};
    double lon_deg{};
    std::uint64_t time_us{};
  };

  std::optional<Fix> trusted_;
  GpsStats stats_;
};

double haversine_m(double lat1_deg, double lon1_deg, double lat2_deg,
                   double lon2_deg) noexcept;

} // namespace mavsentinel

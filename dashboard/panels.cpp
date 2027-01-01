#include "panels.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string>

namespace {

using mavsentinel::AlertKind;
using mavsentinel::GroundStation;
using mavsentinel::LinkState;
using mavsentinel::TrackPoint;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kGap = 12.0f;
constexpr float kBannerHeight = 64.0f;
constexpr float kSideWidth = 340.0f;
constexpr std::uint64_t kRejectedHoldUs = 4'000'000;
constexpr std::uint8_t kModeFlagArmed = 0x80;

struct Box {
  ImVec2 min, max;
  float width() const { return max.x - min.x; }
  float height() const { return max.y - min.y; }
  ImVec2 center() const {
    return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
  }
};

void label(ImDrawList *draw, ImVec2 at, ImU32 color, float size,
           const std::string &text) {
  draw->AddText(ImGui::GetFont(), size, at, color, text.c_str());
}

void panel(ImDrawList *draw, const Box &box, const Theme &theme,
           const char *title) {
  draw->AddRectFilled(box.min, box.max, theme.panel, 6.0f);
  label(draw, {box.min.x + 14, box.min.y + 10}, theme.muted, 15.0f, title);
}

ImVec2 meters_from(const TrackPoint &origin, const TrackPoint &point) {
  constexpr double kMetersPerDeg = 111'195.0;
  const double shrink = std::cos(origin.lat_deg * std::numbers::pi / 180.0);
  return {static_cast<float>((point.lon_deg - origin.lon_deg) * kMetersPerDeg *
                             shrink),
          static_cast<float>((point.lat_deg - origin.lat_deg) * kMetersPerDeg)};
}

void draw_banner(ImDrawList *draw, const Box &box, const GroundStation &station,
                 std::uint64_t now_us, const Theme &theme) {
  ImU32 color = theme.bad;
  std::string title;
  std::string detail;
  if (!station.vehicle().position) {
    color = theme.muted;
    title = "WAITING FOR DRONE";
    detail = "Listening on UDP 14550";
  } else if (station.health().state() == LinkState::Lost) {
    title = "LINK LOST";
    detail = "No frames for more than 2 seconds";
  } else if (station.alert_active(AlertKind::PositionJump, now_us)) {
    title = "FORGED POSITION REJECTED";
    detail = station.alerts().at(AlertKind::PositionJump).detail;
  } else if (station.alert_active(AlertKind::RawGpsMismatch, now_us)) {
    title = "GPS SPOOFING SUSPECTED";
    detail = station.alerts().at(AlertKind::RawGpsMismatch).detail;
  } else if (station.alert_active(AlertKind::UnknownVehicle, now_us)) {
    title = "UNKNOWN VEHICLE IGNORED";
    detail = station.alerts().at(AlertKind::UnknownVehicle).detail;
  } else if (station.alert_active(AlertKind::SequenceAnomaly, now_us)) {
    title = "SUSPICIOUS FRAMES IGNORED";
    detail = station.alerts().at(AlertKind::SequenceAnomaly).detail;
  } else if (station.health().state() == LinkState::Degraded) {
    color = theme.warn;
    title = "LINK DEGRADED";
    detail = "Weak connection, no attack detected";
  } else {
    color = theme.good;
    title = "TELEMETRY TRUSTED";
    detail = "All checks passing";
  }

  const bool alarm = color == theme.bad;
  draw->AddRectFilled(box.min, box.max, alarm ? theme.bad : theme.panel, 6.0f);
  draw->AddRectFilled(box.min, {box.min.x + 6, box.max.y}, color, 6.0f,
                      ImDrawFlags_RoundCornersLeft);
  const ImU32 title_color = alarm ? IM_COL32_WHITE : color;
  const ImU32 detail_color = alarm ? IM_COL32_WHITE : theme.muted;
  const float width =
      ImGui::GetFont()->CalcTextSizeA(20.0f, 4096.0f, 0.0f, detail.c_str()).x;
  label(draw, {box.min.x + 24, box.min.y + 17}, title_color, 30.0f, title);
  label(draw, {box.max.x - width - 20, box.min.y + 22}, detail_color, 20.0f,
        detail);
}

void draw_map(ImDrawList *draw, const Box &box, const GroundStation &station,
              std::uint64_t now_us, const Theme &theme) {
  panel(draw, box, theme, "MAP (meters from start)");
  const auto &vehicle = station.vehicle();
  if (!vehicle.position) {
    return;
  }

  const TrackPoint home = *vehicle.home;
  const auto &rejected = station.rejected();
  const bool show_rejected =
      rejected && now_us - rejected->time_us < kRejectedHoldUs;

  float reach = 30.0f;
  for (const auto &point : vehicle.trail) {
    const ImVec2 m = meters_from(home, point);
    reach = std::max(reach, std::hypot(m.x, m.y));
  }
  if (show_rejected) {
    const ImVec2 m = meters_from(home, rejected->point);
    reach = std::max(reach, std::hypot(m.x, m.y));
  }
  static float view = 30.0f;
  view += (reach * 1.2f - view) * std::min(1.0f, ImGui::GetIO().DeltaTime * 5);

  const ImVec2 mid = box.center();
  const float scale = std::min(box.width(), box.height()) / 2.0f / view;
  const auto to_screen = [&](const TrackPoint &point) {
    const ImVec2 m = meters_from(home, point);
    return ImVec2{mid.x + m.x * scale, mid.y - m.y * scale};
  };

  draw->PushClipRect(box.min, box.max, true);
  const float step = std::pow(10.0f, std::floor(std::log10(view)));
  for (float ring = step; ring < view * 1.5f; ring += step) {
    if (view / step > 5.0f && std::fmod(ring / step, 2.0f) > 0.5f) {
      continue;
    }
    draw->AddCircle(mid, ring * scale, theme.grid, 96, 1.0f);
    const float diagonal = ring * scale * 0.707f;
    label(draw, {mid.x + diagonal + 5, mid.y + diagonal}, theme.muted, 13.0f,
          std::format("{:.0f} m", ring));
  }
  draw->AddLine({box.min.x, mid.y}, {box.max.x, mid.y}, theme.grid);
  draw->AddLine({mid.x, box.min.y}, {mid.x, box.max.y}, theme.grid);

  for (std::size_t i = 1; i < vehicle.trail.size(); ++i) {
    draw->AddLine(to_screen(vehicle.trail[i - 1]), to_screen(vehicle.trail[i]),
                  theme.accent, 2.5f);
  }

  const auto &pos = *vehicle.position;
  const ImVec2 drone = to_screen({pos.lat_deg(), pos.lon_deg(), pos.alt_m()});
  draw->AddLine(to_screen(vehicle.trail.back()), drone, theme.accent, 2.5f);
  if (show_rejected) {
    const ImVec2 fake = to_screen(rejected->point);
    draw->AddLine(drone, fake, theme.bad, 1.5f);
    draw->AddLine({fake.x - 9, fake.y - 9}, {fake.x + 9, fake.y + 9}, theme.bad,
                  4.0f);
    draw->AddLine({fake.x - 9, fake.y + 9}, {fake.x + 9, fake.y - 9}, theme.bad,
                  4.0f);
    label(draw, {fake.x + 16, fake.y - 9}, theme.bad, 18.0f,
          std::format("REJECTED  {:.0f} m away", rejected->distance_m));
  }

  const float heading = static_cast<float>(pos.heading_deg()) * kPi / 180.0f;
  const auto corner = [&](float angle, float radius) {
    return ImVec2{drone.x + std::sin(heading + angle) * radius,
                  drone.y - std::cos(heading + angle) * radius};
  };
  draw->AddTriangleFilled(corner(0, 15), corner(2.5f, 11), corner(-2.5f, 11),
                          theme.text);
  draw->PopClipRect();
}

void draw_horizon(ImDrawList *draw, const Box &box,
                  const GroundStation &station, const Theme &theme) {
  panel(draw, box, theme, "ATTITUDE");
  const auto &attitude = station.vehicle().attitude;
  const float roll = attitude ? attitude->roll : 0.0f;
  const float pitch = attitude ? attitude->pitch : 0.0f;

  const ImVec2 mid{box.center().x, box.center().y + 10};
  const float radius = box.height() / 2.0f - 26.0f;
  const float shift = std::clamp(pitch / (kPi / 4.0f), -0.9f, 0.9f);
  const float half = std::acos(shift);

  draw->AddCircleFilled(mid, radius, theme.sky, 96);
  draw->PathArcTo(mid, radius, kPi / 2.0f - half - roll,
                  kPi / 2.0f + half - roll, 64);
  draw->PathFillConvex(theme.ground);
  draw->AddLine({mid.x - 44, mid.y}, {mid.x - 14, mid.y}, theme.text, 3.0f);
  draw->AddLine({mid.x + 14, mid.y}, {mid.x + 44, mid.y}, theme.text, 3.0f);
  draw->AddCircleFilled(mid, 3.5f, theme.text);

  constexpr float kRadToDeg = 180.0f / kPi;
  label(draw, {box.min.x + 14, box.max.y - 46}, theme.text, 16.0f,
        std::format("R {:+.1f}", roll * kRadToDeg));
  label(draw, {box.min.x + 14, box.max.y - 26}, theme.text, 16.0f,
        std::format("P {:+.1f}", pitch * kRadToDeg));
}

void draw_readouts(ImDrawList *draw, const Box &box,
                   const GroundStation &station, const Theme &theme) {
  panel(draw, box, theme, "FLIGHT");
  const auto &vehicle = station.vehicle();
  ImU32 state_color = theme.muted;
  const char *state = "NO HEARTBEAT";
  if (vehicle.heartbeat) {
    const bool armed = (vehicle.heartbeat->base_mode & kModeFlagArmed) != 0;
    state_color = armed ? theme.warn : theme.good;
    state = armed ? "ARMED" : "DISARMED";
  }
  const float left = box.min.x + 14;
  const float right = box.center().x + 20;

  label(draw, {left, box.min.y + 36}, state_color, 22.0f, state);
  if (vehicle.position) {
    const auto &pos = *vehicle.position;
    label(draw, {right, box.min.y + 36}, theme.text, 22.0f,
          std::format("{:.1f} m", pos.relative_alt / 1000.0));
    label(draw, {right, box.min.y + 64}, theme.muted, 14.0f,
          std::format("{:.1f} m/s", std::hypot(pos.vx, pos.vy) / 100.0));
  }
  label(draw, {left, box.min.y + 64}, theme.muted, 14.0f,
        std::format("{} frames", station.link().stats().frames));
}

void draw_link(ImDrawList *draw, const Box &box, const GroundStation &station,
               const Theme &theme) {
  panel(draw, box, theme, "LINK");
  const auto &health = station.health();
  ImU32 color = theme.muted;
  switch (health.state()) {
  case LinkState::Waiting:
    break;
  case LinkState::Good:
    color = theme.good;
    break;
  case LinkState::Degraded:
    color = theme.warn;
    break;
  case LinkState::Lost:
    color = theme.bad;
    break;
  }
  const float left = box.min.x + 14;
  const float right = box.center().x + 20;
  label(draw, {left, box.min.y + 34}, color, 22.0f, to_string(health.state()));
  if (health.state() == LinkState::Waiting ||
      health.state() == LinkState::Lost) {
    return;
  }
  label(draw, {right, box.min.y + 34}, theme.text, 22.0f,
        std::format("{:.1f}% lost", health.loss_percent()));
  label(draw, {right, box.min.y + 60}, theme.muted, 14.0f,
        std::format("{:.0f} frames/s", health.frames_per_second()));
}

void draw_altitude(ImDrawList *draw, const Box &box,
                   const GroundStation &station, const Theme &theme) {
  panel(draw, box, theme, "ALTITUDE (above sea level)");
  const auto &trail = station.vehicle().trail;
  if (trail.size() < 2) {
    return;
  }
  const auto by_alt = [](const TrackPoint &a, const TrackPoint &b) {
    return a.alt_m < b.alt_m;
  };
  const auto [low, high] = std::ranges::minmax_element(trail, by_alt);
  const double base = low->alt_m;
  const double span = std::max(5.0, high->alt_m - base);

  const float top = box.min.y + 38;
  const float bottom = box.max.y - 14;
  const float width = box.width() - 28;
  draw->PathClear();
  for (std::size_t i = 0; i < trail.size(); ++i) {
    const float x =
        box.min.x + 14 + width * static_cast<float>(i) / (trail.size() - 1);
    const float t = static_cast<float>((trail[i].alt_m - base) / span);
    draw->PathLineTo({x, bottom - t * (bottom - top)});
  }
  draw->PathStroke(theme.accent, 2.0f);
  label(draw, {box.max.x - 76, box.min.y + 10}, theme.text, 15.0f,
        std::format("{:.1f} m", trail.back().alt_m));
}

void draw_alerts(ImDrawList *draw, const Box &box, const GroundStation &station,
                 std::uint64_t now_us, const Theme &theme) {
  panel(draw, box, theme, "ALERTS");
  float y = box.min.y + 38;
  if (station.alerts().empty()) {
    label(draw, {box.min.x + 14, y}, theme.muted, 16.0f, "None");
  }
  for (const auto &[kind, alert] : station.alerts()) {
    const bool active = station.alert_active(kind, now_us);
    label(draw, {box.min.x + 14, y}, active ? theme.bad : theme.text, 17.0f,
          std::format("{}  x{}", to_string(kind), alert.count));
    label(draw, {box.min.x + 14, y + 19}, theme.muted, 14.0f, alert.detail);
    y += 44;
  }
}

} // namespace

void draw_dashboard(const GroundStation &station, std::uint64_t now_us,
                    const Theme &theme) {
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  ImDrawList *draw = ImGui::GetBackgroundDrawList();
  draw->AddRectFilled({0, 0}, size, theme.background);

  const float top = kGap * 2 + kBannerHeight;
  const float side = size.x - kGap - kSideWidth;
  const float right = size.x - kGap;
  const float alt_top = size.y - kGap - 130;

  draw_banner(draw, {{kGap, kGap}, {right, kGap + kBannerHeight}}, station,
              now_us, theme);
  draw_map(draw, {{kGap, top}, {side - kGap, alt_top - kGap}}, station, now_us,
           theme);
  draw_altitude(draw, {{kGap, alt_top}, {side - kGap, size.y - kGap}}, station,
                theme);
  draw_horizon(draw, {{side, top}, {right, top + 176}}, station, theme);
  draw_readouts(draw, {{side, top + 188}, {right, top + 274}}, station, theme);
  draw_link(draw, {{side, top + 286}, {right, top + 372}}, station, theme);
  draw_alerts(draw, {{side, top + 384}, {right, size.y - kGap}}, station,
              now_us, theme);
}

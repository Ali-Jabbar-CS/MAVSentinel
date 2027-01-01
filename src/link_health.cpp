#include <mavsentinel/link_health.hpp>

namespace mavsentinel {
namespace {

constexpr std::uint64_t kWindowUs = 2'000'000;
constexpr std::uint64_t kQuietUs = 500'000;
constexpr std::uint64_t kLostUs = 2'000'000;
constexpr std::uint64_t kMinDegradedUs = 1'000'000;
constexpr double kDegradeAbovePercent = 5.0;
constexpr double kRecoverBelowPercent = 2.0;

} // namespace

void LinkHealth::record(int lost_before, std::uint64_t now_us) {
  window_.push_back({now_us, lost_before});
  lost_in_window_ += lost_before;
  last_frame_us_ = now_us;
  if (state_ == LinkState::Waiting) {
    move_to(LinkState::Good, now_us);
  }
  update(now_us);
}

void LinkHealth::update(std::uint64_t now_us) {
  while (!window_.empty() && now_us - window_.front().time_us > kWindowUs) {
    lost_in_window_ -= window_.front().lost_before;
    window_.pop_front();
  }

  const std::uint64_t quiet_us = now_us - last_frame_us_;
  const double loss = loss_percent();

  switch (state_) {
  case LinkState::Waiting:
    break;
  case LinkState::Good:
    if (quiet_us > kQuietUs || loss > kDegradeAbovePercent) {
      move_to(LinkState::Degraded, now_us);
    }
    break;
  case LinkState::Degraded:
    if (quiet_us > kLostUs) {
      move_to(LinkState::Lost, now_us);
    } else if (quiet_us < kQuietUs && loss < kRecoverBelowPercent &&
               now_us - entered_us_ > kMinDegradedUs) {
      move_to(LinkState::Good, now_us);
    }
    break;
  case LinkState::Lost:
    if (quiet_us < kQuietUs) {
      move_to(LinkState::Degraded, now_us);
    }
    break;
  }
}

double LinkHealth::loss_percent() const noexcept {
  const auto received = static_cast<double>(window_.size());
  const double total = received + lost_in_window_;
  return total > 0.0 ? 100.0 * lost_in_window_ / total : 0.0;
}

double LinkHealth::frames_per_second() const noexcept {
  return static_cast<double>(window_.size()) / (kWindowUs / 1e6);
}

void LinkHealth::move_to(LinkState next, std::uint64_t now_us) {
  state_ = next;
  entered_us_ = now_us;
}

const char *to_string(LinkState state) noexcept {
  switch (state) {
  case LinkState::Waiting:
    return "WAITING";
  case LinkState::Good:
    return "GOOD";
  case LinkState::Degraded:
    return "DEGRADED";
  case LinkState::Lost:
    return "LOST";
  }
  return "unknown";
}

} // namespace mavsentinel

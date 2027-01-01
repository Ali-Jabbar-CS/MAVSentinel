#pragma once

#include <cstdint>
#include <deque>

namespace mavsentinel {

enum class LinkState { Waiting, Good, Degraded, Lost };

class LinkHealth {
public:
  void record(int lost_before, std::uint64_t now_us);
  void update(std::uint64_t now_us);

  LinkState state() const noexcept { return state_; }
  double loss_percent() const noexcept;
  double frames_per_second() const noexcept;

private:
  struct Sample {
    std::uint64_t time_us{};
    int lost_before{};
  };

  void move_to(LinkState next, std::uint64_t now_us);

  std::deque<Sample> window_;
  int lost_in_window_ = 0;
  LinkState state_ = LinkState::Waiting;
  std::uint64_t entered_us_ = 0;
  std::uint64_t last_frame_us_ = 0;
};

const char *to_string(LinkState state) noexcept;

} // namespace mavsentinel

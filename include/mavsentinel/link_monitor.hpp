#pragma once

#include <mavsentinel/frame.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

namespace mavsentinel {

enum class LinkEvent { FirstFrame, InSequence, Gap, Ahead, Backward, Resumed };

struct Observation {
  LinkEvent event{};
  std::uint8_t sysid{};
  std::uint8_t compid{};
  std::uint8_t seq{};
  int distance{};
  int injected{};
  int lost{};

  bool accepted() const noexcept {
    return trusted() || event == LinkEvent::Gap;
  }

  bool trusted() const noexcept {
    return event == LinkEvent::FirstFrame || event == LinkEvent::InSequence ||
           event == LinkEvent::Resumed;
  }
};

struct LinkStats {
  std::uint64_t frames = 0;
  std::uint64_t gaps = 0;
  std::uint64_t frames_lost = 0;
  std::uint64_t ahead = 0;
  std::uint64_t backward = 0;
  std::uint64_t resumes = 0;
};

class LinkMonitor {
public:
  explicit LinkMonitor(std::uint64_t silence_timeout_us = 2'000'000) noexcept
      : silence_timeout_us_(silence_timeout_us) {}

  Observation observe(const Frame &frame, std::uint64_t now_us);
  bool is_silent(std::uint64_t now_us) const noexcept;
  const LinkStats &stats() const noexcept { return stats_; }
  std::size_t source_count() const noexcept { return sources_.size(); }

private:
  struct Candidate {
    std::uint8_t next_seq{};
    std::uint64_t since_us{};
    int skipped{};
  };

  struct SourceState {
    std::uint8_t last_seq{};
    std::uint64_t last_seen_us{};
    std::optional<Candidate> candidate{};
    int rejected{};
  };

  std::map<std::uint16_t, SourceState> sources_;
  LinkStats stats_;
  std::uint64_t silence_timeout_us_;
  std::uint64_t last_frame_us_ = 0;
  bool seen_any_ = false;
};

const char *to_string(LinkEvent event) noexcept;

} // namespace mavsentinel

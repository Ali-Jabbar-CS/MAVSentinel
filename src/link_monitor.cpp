#include <algorithm>
#include <mavsentinel/link_monitor.hpp>

namespace mavsentinel {
namespace {

constexpr int kHalfSeqSpace = 128;
constexpr int kMaxGap = 8;
constexpr int kReorderWindow = 32;
constexpr std::uint64_t kTakeoverUs = 50'000;

} // namespace

Observation LinkMonitor::observe(const Frame &frame, std::uint64_t now_us) {
  ++stats_.frames;
  seen_any_ = true;
  last_frame_us_ = now_us;

  Observation result{
      .event = LinkEvent::InSequence,
      .sysid = frame.sysid,
      .compid = frame.compid,
      .seq = frame.seq,
      .distance = 0,
      .injected = 0,
      .lost = 0,
  };

  const auto key =
      static_cast<std::uint16_t>((frame.sysid << 8) | frame.compid);
  auto it = sources_.find(key);
  if (it == sources_.end()) {
    sources_.emplace(
        key, SourceState{.last_seq = frame.seq, .last_seen_us = now_us});
    result.event = LinkEvent::FirstFrame;
    return result;
  }

  SourceState &source = it->second;
  const bool after_silence = now_us - source.last_seen_us > silence_timeout_us_;
  const auto expected = static_cast<std::uint8_t>(source.last_seq + 1);
  const int delta = static_cast<std::uint8_t>(frame.seq - expected);

  if (after_silence) {
    ++stats_.resumes;
    source = SourceState{.last_seq = frame.seq, .last_seen_us = now_us};
    result.event = LinkEvent::Resumed;
    return result;
  }

  const bool continues_candidate =
      source.candidate &&
      static_cast<std::uint8_t>(frame.seq - source.candidate->next_seq) <=
          kMaxGap;

  if (delta > kMaxGap) {
    if (!continues_candidate) {
      source.candidate =
          Candidate{.next_seq = 0, .since_us = now_us, .skipped = delta};
    }
    source.candidate->next_seq = static_cast<std::uint8_t>(frame.seq + 1);
    if (std::min(delta, 256 - delta) > kReorderWindow) {
      ++source.rejected;
    }

    if (now_us - source.candidate->since_us >= kTakeoverUs) {
      ++stats_.resumes;
      result.lost = source.candidate->skipped;
      stats_.frames_lost += static_cast<std::uint64_t>(result.lost);
      source = SourceState{.last_seq = frame.seq, .last_seen_us = now_us};
      result.event = LinkEvent::Resumed;
      return result;
    }
    if (delta >= kHalfSeqSpace) {
      ++stats_.backward;
      result.event = LinkEvent::Backward;
      result.distance = 256 - delta;
    } else {
      ++stats_.ahead;
      result.event = LinkEvent::Ahead;
      result.distance = delta;
    }
    return result;
  }

  if (!continues_candidate) {
    result.injected = source.rejected;
  }

  if (delta > 0) {
    ++stats_.gaps;
    stats_.frames_lost += static_cast<std::uint64_t>(delta);
    result.event = LinkEvent::Gap;
    result.distance = delta;
    result.lost = delta;
  }

  source = SourceState{.last_seq = frame.seq, .last_seen_us = now_us};
  return result;
}

bool LinkMonitor::is_silent(std::uint64_t now_us) const noexcept {
  return seen_any_ && now_us - last_frame_us_ > silence_timeout_us_;
}

const char *to_string(LinkEvent event) noexcept {
  switch (event) {
  case LinkEvent::FirstFrame:
    return "first frame";
  case LinkEvent::InSequence:
    return "in sequence";
  case LinkEvent::Gap:
    return "gap";
  case LinkEvent::Ahead:
    return "ahead";
  case LinkEvent::Backward:
    return "backward";
  case LinkEvent::Resumed:
    return "resumed";
  }
  return "unknown";
}

} // namespace mavsentinel

#include <gtest/gtest.h>
#include <mavsentinel/frame.hpp>
#include <mavsentinel/link_monitor.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstdint>
#include <filesystem>

using mavsentinel::Frame;
using mavsentinel::LinkEvent;
using mavsentinel::LinkMonitor;

namespace {

constexpr std::uint64_t kMs = 1'000;

Frame make_frame(std::uint8_t seq, std::uint8_t sysid = 1,
                 std::uint8_t compid = 1) {
  Frame frame;
  frame.seq = seq;
  frame.sysid = sysid;
  frame.compid = compid;
  return frame;
}

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

} // namespace

TEST(LinkMonitor, InSequenceStreamHasNoAnomalies) {
  LinkMonitor monitor;
  EXPECT_EQ(monitor.observe(make_frame(0), 0).event, LinkEvent::FirstFrame);
  for (std::uint8_t seq = 1; seq < 10; ++seq) {
    EXPECT_EQ(monitor.observe(make_frame(seq), seq * 10 * kMs).event,
              LinkEvent::InSequence);
  }
  EXPECT_EQ(monitor.stats().gaps, 0u);
  EXPECT_EQ(monitor.stats().backward, 0u);
}

TEST(LinkMonitor, SequenceWrapsFrom255To0) {
  LinkMonitor monitor;
  monitor.observe(make_frame(254), 0);
  EXPECT_EQ(monitor.observe(make_frame(255), 10 * kMs).event,
            LinkEvent::InSequence);
  EXPECT_EQ(monitor.observe(make_frame(0), 20 * kMs).event,
            LinkEvent::InSequence);
  EXPECT_EQ(monitor.observe(make_frame(1), 30 * kMs).event,
            LinkEvent::InSequence);
}

TEST(LinkMonitor, DetectsGapAndCountsLostFrames) {
  LinkMonitor monitor;
  monitor.observe(make_frame(10), 0);
  monitor.observe(make_frame(11), 10 * kMs);
  const auto observation = monitor.observe(make_frame(15), 20 * kMs);
  EXPECT_EQ(observation.event, LinkEvent::Gap);
  EXPECT_EQ(observation.distance, 3);
  EXPECT_EQ(monitor.stats().frames_lost, 3u);
}

TEST(LinkMonitor, FlagsReplayedFrameWithoutLosingTrack) {
  LinkMonitor monitor;
  monitor.observe(make_frame(10), 0);
  monitor.observe(make_frame(11), 10 * kMs);
  monitor.observe(make_frame(12), 20 * kMs);
  const auto replay = monitor.observe(make_frame(11), 25 * kMs);
  EXPECT_EQ(replay.event, LinkEvent::Backward);
  EXPECT_EQ(replay.distance, 2);
  EXPECT_EQ(monitor.observe(make_frame(13), 30 * kMs).event,
            LinkEvent::InSequence);
}

TEST(LinkMonitor, JumpAfterSilenceIsResumeNotAttack) {
  LinkMonitor monitor;
  monitor.observe(make_frame(10), 0);
  const auto observation = monitor.observe(make_frame(200), 3'000 * kMs);
  EXPECT_EQ(observation.event, LinkEvent::Resumed);
  EXPECT_EQ(monitor.stats().gaps, 0u);
  EXPECT_EQ(monitor.stats().backward, 0u);
}

TEST(LinkMonitor, NextRealFrameExposesInjectedOne) {
  LinkMonitor monitor;
  monitor.observe(make_frame(10), 0);
  const auto forged = monitor.observe(make_frame(100), 1 * kMs);
  EXPECT_EQ(forged.event, LinkEvent::Ahead);
  EXPECT_FALSE(forged.trusted());
  const auto real = monitor.observe(make_frame(11), 2 * kMs);
  EXPECT_TRUE(real.trusted());
  EXPECT_EQ(real.injected, 1);
}

TEST(LinkMonitor, ForgedStreamCannotTakeOverLiveLink) {
  LinkMonitor monitor;
  std::uint64_t now = 0;
  int injected = 0;
  for (int i = 0; i < 200; ++i) {
    now += 2 * kMs;
    const auto real =
        monitor.observe(make_frame(static_cast<std::uint8_t>(i)), now);
    EXPECT_TRUE(real.trusted());
    injected += real.injected;
    now += 1 * kMs;
    const auto forged =
        monitor.observe(make_frame(static_cast<std::uint8_t>(i + 150)), now);
    EXPECT_FALSE(forged.trusted());
  }
  EXPECT_EQ(injected, 199);
}

TEST(LinkMonitor, BurstLossRecoversWithoutBlamingTheDrone) {
  for (int lost = 9; lost < 256; ++lost) {
    LinkMonitor monitor;
    monitor.observe(make_frame(0), 0);
    std::uint64_t now = 0;
    bool trusted = false;
    for (int i = 1; i <= 25; ++i) {
      now += 3 * kMs;
      const auto obs =
          monitor.observe(make_frame(static_cast<std::uint8_t>(lost + i)), now);
      EXPECT_EQ(obs.injected, 0) << "lost " << lost;
      trusted = obs.trusted();
    }
    EXPECT_TRUE(trusted) << "lost " << lost;
  }
}
TEST(LinkMonitor, ReorderedFramesAreIgnoredWithoutBlame) {
  LinkMonitor monitor;
  monitor.observe(make_frame(10), 0);
  EXPECT_FALSE(monitor.observe(make_frame(30), 3 * kMs).trusted());
  EXPECT_EQ(monitor.observe(make_frame(11), 4 * kMs).injected, 0);
  monitor.observe(make_frame(13), 6 * kMs);
  EXPECT_FALSE(monitor.observe(make_frame(12), 7 * kMs).trusted());
  EXPECT_EQ(monitor.observe(make_frame(14), 9 * kMs).injected, 0);
}

TEST(LinkMonitor, RecoversFromBurstOnALossyLink) {
  LinkMonitor monitor;
  monitor.observe(make_frame(0), 0);
  bool trusted = false;
  for (int i = 0; i < 40; ++i) {
    if (i % 3 == 0) {
      continue;
    }
    const auto obs =
        monitor.observe(make_frame(static_cast<std::uint8_t>(61 + i)),
                        static_cast<std::uint64_t>(3 * i + 3) * kMs);
    EXPECT_EQ(obs.injected, 0);
    trusted = trusted || obs.trusted();
  }
  EXPECT_TRUE(trusted);
}

TEST(LinkMonitor, BurstLossIsCounted) {
  LinkMonitor monitor;
  monitor.observe(make_frame(0), 0);
  int lost = 0;
  for (int i = 0; i < 20; ++i) {
    lost += monitor
                .observe(make_frame(static_cast<std::uint8_t>(61 + i)),
                         static_cast<std::uint64_t>(3 * i + 3) * kMs)
                .lost;
  }
  EXPECT_EQ(lost, 60);
}

TEST(LinkMonitor, TracksEachSourceSeparately) {
  LinkMonitor monitor;
  monitor.observe(make_frame(5, 1, 1), 0);
  EXPECT_EQ(monitor.observe(make_frame(100, 2, 1), 5 * kMs).event,
            LinkEvent::FirstFrame);
  EXPECT_EQ(monitor.observe(make_frame(6, 1, 1), 10 * kMs).event,
            LinkEvent::InSequence);
  EXPECT_EQ(monitor.source_count(), 2u);
}

TEST(LinkMonitor, ReportsSilenceAfterTimeout) {
  LinkMonitor monitor;
  EXPECT_FALSE(monitor.is_silent(0));
  monitor.observe(make_frame(1), 0);
  EXPECT_FALSE(monitor.is_silent(1'000 * kMs));
  EXPECT_TRUE(monitor.is_silent(3'000 * kMs));
}

TEST(LinkMonitor, FixtureCaptureHasNoAnomalies) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  mavsentinel::FrameParser parser;
  LinkMonitor monitor;
  for (const auto &datagram : *datagrams) {
    for (const auto &frame : parser.feed(datagram.payload)) {
      monitor.observe(frame, datagram.timestamp_us);
    }
  }
  EXPECT_EQ(monitor.stats().frames, 500u);
  EXPECT_EQ(monitor.stats().gaps, 0u);
  EXPECT_EQ(monitor.stats().backward, 0u);
  EXPECT_EQ(monitor.source_count(), 1u);
}

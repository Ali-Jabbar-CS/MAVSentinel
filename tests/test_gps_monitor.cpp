#include <gtest/gtest.h>
#include <mavsentinel/frame.hpp>
#include <mavsentinel/gps_monitor.hpp>
#include <mavsentinel/messages.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstdint>
#include <filesystem>
#include <variant>

using mavsentinel::GlobalPositionInt;
using mavsentinel::GpsEvent;
using mavsentinel::GpsMonitor;
using mavsentinel::GpsRawInt;

namespace {

constexpr std::uint64_t kMs = 1'000;
constexpr double kHomeLat = 47.397743;
constexpr double kHomeLon = 8.545594;
constexpr double kOneMetreLat = 1.0 / 111'195.0;

GlobalPositionInt estimate_at(double metres_north) {
  GlobalPositionInt p;
  p.lat =
      static_cast<std::int32_t>((kHomeLat + metres_north * kOneMetreLat) * 1e7);
  p.lon = static_cast<std::int32_t>(kHomeLon * 1e7);
  return p;
}

GpsRawInt raw_at(double metres_north, std::uint8_t fix_type = 3) {
  GpsRawInt r;
  r.lat =
      static_cast<std::int32_t>((kHomeLat + metres_north * kOneMetreLat) * 1e7);
  r.lon = static_cast<std::int32_t>(kHomeLon * 1e7);
  r.fix_type = fix_type;
  return r;
}

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

} // namespace

TEST(GpsMonitor, HaversineKnownDistance) {
  EXPECT_NEAR(mavsentinel::haversine_m(47.0, 8.0, 47.0, 8.0), 0.0, 1e-6);
  EXPECT_NEAR(mavsentinel::haversine_m(47.0, 8.0, 48.0, 8.0), 111'195.0, 1.0);
}

TEST(GpsMonitor, FirstEstimateIsFirstFix) {
  GpsMonitor gps;
  const auto obs = gps.observe_estimate(estimate_at(0), 0);
  EXPECT_EQ(obs.event, GpsEvent::FirstFix);
  EXPECT_TRUE(obs.trusted());
}

TEST(GpsMonitor, FastFlightIsConsistent) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  const auto obs = gps.observe_estimate(estimate_at(30), 1'000 * kMs);
  EXPECT_EQ(obs.event, GpsEvent::Consistent);
  EXPECT_NEAR(obs.distance_m, 30.0, 0.1);
  EXPECT_NEAR(obs.limit_m, 55.0, 1e-9);
}

TEST(GpsMonitor, TeleportIsImpossibleJump) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  const auto obs = gps.observe_estimate(estimate_at(1'112), 20 * kMs);
  EXPECT_EQ(obs.event, GpsEvent::ImpossibleJump);
  EXPECT_FALSE(obs.trusted());
}

TEST(GpsMonitor, RejectedJumpDoesNotMoveBaseline) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  gps.observe_estimate(estimate_at(1'112), 20 * kMs);
  const auto real = gps.observe_estimate(estimate_at(0), 40 * kMs);
  EXPECT_EQ(real.event, GpsEvent::Consistent);
  EXPECT_EQ(gps.stats().impossible_jumps, 1u);
}

TEST(GpsMonitor, SlowDriftIsCaughtWhileRealFixesArrive) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  std::uint64_t now = 0;
  double caught_at_m = 0.0;
  for (int metres = 1; metres <= 20 && caught_at_m == 0.0; ++metres) {
    now += 10 * kMs;
    const auto forged = gps.observe_estimate(estimate_at(metres), now);
    if (forged.event == GpsEvent::ImpossibleJump) {
      caught_at_m = metres;
    }
    now += 10 * kMs;
    gps.observe_estimate(estimate_at(0), now);
  }
  EXPECT_EQ(caught_at_m, 6.0);
}

TEST(GpsMonitor, RawFixNearEstimateIsConsistent) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  EXPECT_EQ(gps.observe_raw(raw_at(3), 20 * kMs).event, GpsEvent::Consistent);
}

TEST(GpsMonitor, RawFixFarFromEstimateIsSourceMismatch) {
  GpsMonitor gps;
  gps.observe_estimate(estimate_at(0), 0);
  const auto obs = gps.observe_raw(raw_at(50), 20 * kMs);
  EXPECT_EQ(obs.event, GpsEvent::SourceMismatch);
  EXPECT_NEAR(obs.distance_m, 50.0, 0.1);
  EXPECT_EQ(gps.stats().source_mismatches, 1u);
}

TEST(GpsMonitor, RawFixNeedsEstimateAnd3dFix) {
  GpsMonitor gps;
  EXPECT_EQ(gps.observe_raw(raw_at(0), 0).event, GpsEvent::NoReference);
  gps.observe_estimate(estimate_at(0), 0);
  EXPECT_EQ(gps.observe_raw(raw_at(50, 1), 0).event, GpsEvent::NoReference);
}

TEST(GpsMonitor, FixtureCaptureHasNoGpsAnomalies) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  mavsentinel::FrameParser parser;
  GpsMonitor gps;
  for (const auto &datagram : *datagrams) {
    for (const auto &frame : parser.feed(datagram.payload)) {
      const auto message = mavsentinel::decode_message(frame);
      if (!message) {
        continue;
      }
      if (const auto *pos = std::get_if<GlobalPositionInt>(&*message)) {
        gps.observe_estimate(*pos, datagram.timestamp_us);
      } else if (const auto *raw = std::get_if<GpsRawInt>(&*message)) {
        gps.observe_raw(*raw, datagram.timestamp_us);
      }
    }
  }
  EXPECT_EQ(gps.stats().estimates, 67u);
  EXPECT_EQ(gps.stats().raw_fixes, 7u);
  EXPECT_EQ(gps.stats().impossible_jumps, 0u);
  EXPECT_EQ(gps.stats().source_mismatches, 0u);
}

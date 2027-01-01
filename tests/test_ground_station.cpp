#include <gtest/gtest.h>
#include <mavsentinel/crc.hpp>
#include <mavsentinel/ground_station.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstdint>
#include <filesystem>
#include <vector>

using mavsentinel::AlertKind;
using mavsentinel::GroundStation;
using mavsentinel::LinkState;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::uint64_t kMs = 1'000;
constexpr std::uint8_t kArmed = 0x80;
constexpr std::int32_t kHomeLat = 473'977'430;
constexpr std::int32_t kHomeLon = 85'455'940;
constexpr std::int32_t kOneKmNorth = 89'932;

void put_i32(Bytes &out, std::int32_t value) {
  const auto bits = static_cast<std::uint32_t>(value);
  for (int shift = 0; shift < 32; shift += 8) {
    out.push_back(static_cast<std::uint8_t>(bits >> shift));
  }
}

Bytes make_frame(std::uint8_t seq, std::uint8_t sysid, std::uint8_t msgid,
                 const Bytes &payload) {
  const auto length = static_cast<std::uint8_t>(payload.size());
  Bytes body{length, 0, 0, seq, sysid, 1, msgid, 0, 0};
  body.insert(body.end(), payload.begin(), payload.end());
  const std::uint16_t crc =
      mavsentinel::frame_crc(body, *mavsentinel::crc_extra_for(msgid));

  Bytes frame{mavsentinel::kMavlinkV2Magic};
  frame.insert(frame.end(), body.begin(), body.end());
  frame.push_back(static_cast<std::uint8_t>(crc & 0xff));
  frame.push_back(static_cast<std::uint8_t>(crc >> 8));
  return frame;
}

Bytes heartbeat(std::uint8_t seq, std::uint8_t base_mode,
                std::uint8_t sysid = 1) {
  return make_frame(seq, sysid, 0, {0, 0, 0, 0, 2, 12, base_mode, 4, 3});
}

Bytes position(std::uint8_t seq, std::int32_t lat) {
  Bytes payload;
  put_i32(payload, 0);
  put_i32(payload, lat);
  put_i32(payload, kHomeLon);
  put_i32(payload, 489'400);
  payload.resize(28);
  return make_frame(seq, 1, 33, payload);
}

Bytes raw_gps(std::uint8_t seq, std::int32_t lat) {
  Bytes payload(8);
  put_i32(payload, lat);
  put_i32(payload, kHomeLon);
  put_i32(payload, 489'400);
  payload.resize(28);
  payload.push_back(3);
  payload.push_back(10);
  return make_frame(seq, 1, 24, payload);
}

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

} // namespace

TEST(GroundStation, ShowsTrustedTelemetry) {
  GroundStation station;
  station.ingest(heartbeat(0, 0), 0);
  station.ingest(position(1, kHomeLat), 10 * kMs);
  ASSERT_TRUE(station.vehicle().heartbeat.has_value());
  ASSERT_TRUE(station.vehicle().position.has_value());
  EXPECT_EQ(station.vehicle().position->lat, kHomeLat);
  EXPECT_TRUE(station.alerts().empty());
}

TEST(GroundStation, ForgedArmedHeartbeatIsNotShown) {
  GroundStation station;
  station.ingest(heartbeat(0, 0), 0);
  station.ingest(heartbeat(200, kArmed), 10 * kMs);
  EXPECT_EQ(station.vehicle().heartbeat->base_mode, 0);
  station.ingest(heartbeat(1, 0), 12 * kMs);
  EXPECT_TRUE(station.alert_active(AlertKind::SequenceAnomaly, 12 * kMs));
}

TEST(GroundStation, UnknownVehicleIsNotShown) {
  GroundStation station;
  station.ingest(heartbeat(0, kArmed, 2), 0);
  EXPECT_FALSE(station.vehicle().heartbeat.has_value());
  EXPECT_TRUE(station.alert_active(AlertKind::UnknownVehicle, 0));
}

TEST(GroundStation, TeleportWithCorrectSequenceIsStillRejected) {
  GroundStation station;
  station.ingest(position(0, kHomeLat), 0);
  station.ingest(position(1, kHomeLat + kOneKmNorth), 20 * kMs);
  EXPECT_EQ(station.vehicle().position->lat, kHomeLat);
  ASSERT_TRUE(station.rejected().has_value());
  EXPECT_NEAR(station.rejected()->distance_m, 1'000.0, 1.0);
  EXPECT_FALSE(station.alerts().contains(AlertKind::SequenceAnomaly));
}

TEST(GroundStation, RawGpsMismatchRaisesAlert) {
  GroundStation station;
  station.ingest(position(0, kHomeLat), 0);
  station.ingest(raw_gps(1, kHomeLat + kOneKmNorth), 20 * kMs);
  EXPECT_TRUE(station.alert_active(AlertKind::RawGpsMismatch, 20 * kMs));
  EXPECT_TRUE(station.rejected().has_value());
}

TEST(GroundStation, OneForgedFrameRaisesOneAlert) {
  GroundStation station;
  std::uint64_t now = 0;
  for (int i = 0; i < 400; ++i) {
    now += 3 * kMs;
    station.ingest(heartbeat(static_cast<std::uint8_t>(i), 0), now);
    if (i == 50) {
      station.ingest(heartbeat(150, kArmed), now);
    }
  }
  EXPECT_EQ(station.alerts().at(AlertKind::SequenceAnomaly).count, 1u);
}

TEST(GroundStation, TruncatedPacketCannotSwallowRealOnes) {
  GroundStation station;
  station.ingest(heartbeat(0, 0), 0);
  const Bytes truncated{0xfd, 255, 0, 0, 9, 1, 1, 0xff, 0xff, 0xff};
  station.ingest(truncated, 1 * kMs);
  station.ingest(position(1, kHomeLat), 2 * kMs);
  EXPECT_TRUE(station.vehicle().position.has_value());
}
TEST(GroundStation, LossyLinkDegradesWithoutAnyAlert) {
  GroundStation station;
  std::uint64_t now = 0;
  for (int i = 0; i < 1'000; ++i) {
    now += 3 * kMs;
    if (i % 5 != 0) {
      station.ingest(heartbeat(static_cast<std::uint8_t>(i), 0), now);
    }
  }
  EXPECT_EQ(station.health().state(), LinkState::Degraded);
  EXPECT_NEAR(station.health().loss_percent(), 20.0, 1.0);
  EXPECT_TRUE(station.alerts().empty());
}

TEST(GroundStation, AttackDoesNotLowerLinkHealth) {
  GroundStation station;
  std::uint64_t now = 0;
  for (int i = 0; i < 1'000; ++i) {
    now += 3 * kMs;
    station.ingest(heartbeat(static_cast<std::uint8_t>(i), 0), now);
    if (i % 30 == 29) {
      station.ingest(heartbeat(static_cast<std::uint8_t>(i + 100), kArmed),
                     now);
    }
  }
  EXPECT_EQ(station.health().state(), LinkState::Good);
  EXPECT_EQ(station.alerts().at(AlertKind::SequenceAnomaly).count, 33u);
}

TEST(GroundStation, AlertExpires) {
  GroundStation station;
  station.ingest(heartbeat(0, 0, 2), 0);
  EXPECT_TRUE(station.alert_active(AlertKind::UnknownVehicle, 1'000 * kMs));
  EXPECT_FALSE(station.alert_active(AlertKind::UnknownVehicle, 4'000 * kMs));
}

TEST(GroundStation, HomeStaysPutWhenTrailIsFull) {
  GroundStation station;
  for (int i = 0; i < 3'500; ++i) {
    station.ingest(position(static_cast<std::uint8_t>(i), kHomeLat + i * 10),
                   static_cast<std::uint64_t>(i) * 100 * kMs);
  }
  EXPECT_EQ(station.vehicle().trail.size(), 3'000u);
  EXPECT_NEAR(station.vehicle().home->lat_deg, kHomeLat / 1e7, 1e-9);
  EXPECT_GT(station.vehicle().trail.front().lat_deg, kHomeLat / 1e7);
}

TEST(GroundStation, FixtureShowsDisarmedDroneWithNoAlerts) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  GroundStation station;
  for (const auto &datagram : *datagrams) {
    station.ingest(datagram.payload, datagram.timestamp_us);
  }
  ASSERT_TRUE(station.vehicle().heartbeat.has_value());
  EXPECT_EQ(station.vehicle().heartbeat->base_mode & kArmed, 0);
  EXPECT_TRUE(station.vehicle().attitude.has_value());
  EXPECT_TRUE(station.vehicle().position.has_value());
  EXPECT_TRUE(station.alerts().empty());
}

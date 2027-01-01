#include <gtest/gtest.h>
#include <mavsentinel/frame.hpp>
#include <mavsentinel/messages.hpp>
#include <mavsentinel/pcap.hpp>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <variant>
#include <vector>

using mavsentinel::Attitude;
using mavsentinel::Frame;
using mavsentinel::FrameParser;
using mavsentinel::GlobalPositionInt;
using mavsentinel::GpsRawInt;
using mavsentinel::Heartbeat;

namespace {

const std::vector<std::uint8_t> kAttitudeFrame{
    0xfd, 0x1c, 0x00, 0x00, 0xdd, 0x01, 0x01, 0x1e, 0x00, 0x00,
    0x58, 0x4b, 0x04, 0x00, 0xa3, 0xcd, 0x21, 0xbb, 0x38, 0x4e,
    0xa9, 0xba, 0xd7, 0x96, 0x11, 0xbc, 0x20, 0xc6, 0xa5, 0x3b,
    0xc2, 0x02, 0xe0, 0x39, 0x5c, 0x19, 0x56, 0x3a, 0x04, 0xaa,
};

const std::vector<std::uint8_t> kGlobalPositionFrame{
    0xfd, 0x1c, 0x00, 0x00, 0xdf, 0x01, 0x01, 0x21, 0x00, 0x00,
    0x5c, 0x4b, 0x04, 0x00, 0x56, 0x52, 0x40, 0x1c, 0x41, 0xf4,
    0x17, 0x05, 0xcd, 0x77, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xff, 0xff, 0xfc, 0xff, 0x00, 0x00, 0x6c, 0x8c, 0x65, 0x32,
};

const std::vector<std::uint8_t> kGpsRawFrame{
    0xfd, 0x2c, 0x00, 0x00, 0xac, 0x01, 0x01, 0x18, 0x00, 0x00, 0xe0, 0xae,
    0xd8, 0x10, 0x00, 0x00, 0x00, 0x00, 0x5a, 0x52, 0x40, 0x1c, 0x46, 0xf4,
    0x17, 0x05, 0xdc, 0x77, 0x07, 0x00, 0x46, 0x00, 0x6e, 0x00, 0x06, 0x00,
    0x76, 0x1a, 0x03, 0x0a, 0xdc, 0x77, 0x07, 0x00, 0x84, 0x03, 0x00, 0x00,
    0xf4, 0x06, 0x00, 0x00, 0x90, 0x01, 0x4e, 0xb5,
};

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

Frame parse_one(const std::vector<std::uint8_t> &bytes) {
  FrameParser parser;
  auto frames = parser.feed(bytes);
  EXPECT_EQ(frames.size(), 1u);
  return frames.at(0);
}

} // namespace

TEST(Messages, DecodesAttitudeFromCapture) {
  const auto message = mavsentinel::decode_message(parse_one(kAttitudeFrame));
  ASSERT_TRUE(message.has_value());
  const auto *attitude = std::get_if<Attitude>(&*message);
  ASSERT_NE(attitude, nullptr);
  EXPECT_EQ(attitude->time_boot_ms, 281432u);
  EXPECT_FLOAT_EQ(attitude->roll, -0.0024689219f);
  EXPECT_FLOAT_EQ(attitude->pitch, -0.0012916988f);
  EXPECT_FLOAT_EQ(attitude->yaw, -0.0088860607f);
}

TEST(Messages, DecodesGlobalPositionFromCapture) {
  const auto message =
      mavsentinel::decode_message(parse_one(kGlobalPositionFrame));
  ASSERT_TRUE(message.has_value());
  const auto *position = std::get_if<GlobalPositionInt>(&*message);
  ASSERT_NE(position, nullptr);
  EXPECT_NEAR(position->lat_deg(), 47.397743, 1e-6);
  EXPECT_NEAR(position->lon_deg(), 8.5455937, 1e-6);
  EXPECT_NEAR(position->alt_m(), 489.421, 1e-3);
  EXPECT_EQ(position->vx, -1);
  EXPECT_EQ(position->vy, -4);
  EXPECT_NEAR(position->heading_deg(), 359.48, 1e-9);
}

TEST(Messages, DecodesGpsRawIntFromCapture) {
  const auto message = mavsentinel::decode_message(parse_one(kGpsRawFrame));
  ASSERT_TRUE(message.has_value());
  const auto *raw = std::get_if<GpsRawInt>(&*message);
  ASSERT_NE(raw, nullptr);
  EXPECT_EQ(raw->time_usec, 282636000u);
  EXPECT_NEAR(raw->lat_deg(), 47.3977434, 1e-7);
  EXPECT_NEAR(raw->lon_deg(), 8.5455942, 1e-7);
  EXPECT_EQ(raw->satellites_visible, 10);
  EXPECT_TRUE(raw->has_3d_fix());
}

TEST(Messages, ZeroFillsTruncatedPayload) {
  Frame frame;
  frame.msgid = mavsentinel::kMsgHeartbeat;
  frame.payload = {0x00, 0x00, 0x00, 0x00, 0x02, 0x0c};

  const auto message = mavsentinel::decode_message(frame);
  ASSERT_TRUE(message.has_value());
  const auto *heartbeat = std::get_if<Heartbeat>(&*message);
  ASSERT_NE(heartbeat, nullptr);
  EXPECT_EQ(heartbeat->type, 2);
  EXPECT_EQ(heartbeat->autopilot, 12);
  EXPECT_EQ(heartbeat->base_mode, 0);
  EXPECT_EQ(heartbeat->mavlink_version, 0);
}

TEST(Messages, UnknownMessageReturnsNothing) {
  Frame frame;
  frame.msgid = 999999;
  EXPECT_FALSE(mavsentinel::decode_message(frame).has_value());
}

TEST(Messages, DroneSitsLevelAtZurichHomeInFixture) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  FrameParser parser;
  int attitudes = 0;
  int positions = 0;
  for (const auto &datagram : *datagrams) {
    for (const auto &frame : parser.feed(datagram.payload)) {
      const auto message = mavsentinel::decode_message(frame);
      if (!message) {
        continue;
      }
      if (const auto *attitude = std::get_if<Attitude>(&*message)) {
        ++attitudes;
        EXPECT_LT(std::abs(attitude->roll), 0.1f);
        EXPECT_LT(std::abs(attitude->pitch), 0.1f);
      }
      if (const auto *position = std::get_if<GlobalPositionInt>(&*message)) {
        ++positions;
        EXPECT_NEAR(position->lat_deg(), 47.3977, 1e-3);
        EXPECT_NEAR(position->lon_deg(), 8.5456, 1e-3);
      }
    }
  }
  EXPECT_EQ(attitudes, 67);
  EXPECT_EQ(positions, 67);
}

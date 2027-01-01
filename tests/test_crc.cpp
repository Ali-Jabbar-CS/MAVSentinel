#include <gtest/gtest.h>
#include <mavsentinel/crc.hpp>
#include <mavsentinel/frame.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

using mavsentinel::FrameParser;

namespace {

const std::vector<std::uint8_t> kAttitudeFrame{
    0xfd, 0x1c, 0x00, 0x00, 0xdd, 0x01, 0x01, 0x1e, 0x00, 0x00,
    0x58, 0x4b, 0x04, 0x00, 0xa3, 0xcd, 0x21, 0xbb, 0x38, 0x4e,
    0xa9, 0xba, 0xd7, 0x96, 0x11, 0xbc, 0x20, 0xc6, 0xa5, 0x3b,
    0xc2, 0x02, 0xe0, 0x39, 0x5c, 0x19, 0x56, 0x3a, 0x04, 0xaa,
};

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

} // namespace

TEST(Crc, MatchesCapturedAttitudeFrame) {
  const std::span frame{kAttitudeFrame};
  EXPECT_EQ(mavsentinel::frame_crc(frame.subspan(1, 9 + 28), 39), 0xaa04);
}

TEST(Crc, UnknownMessageHasNoCrcExtra) {
  EXPECT_FALSE(mavsentinel::crc_extra_for(999999).has_value());
}
TEST(FrameParserCrc, CutOffFrameDoesNotEatTheNextOne) {
  std::vector<std::uint8_t> bytes(kAttitudeFrame.begin(),
                                  kAttitudeFrame.begin() + 12);
  bytes.insert(bytes.end(), kAttitudeFrame.begin(), kAttitudeFrame.end());

  FrameParser parser;
  const auto frames = parser.feed(bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_TRUE(frames[0].crc_verified);
}

TEST(FrameParserCrc, DropsCorruptedFrameAndResyncs) {
  std::vector<std::uint8_t> bytes = kAttitudeFrame;
  bytes[20] ^= 0x01;
  bytes.insert(bytes.end(), kAttitudeFrame.begin(), kAttitudeFrame.end());

  FrameParser parser;
  const auto frames = parser.feed(bytes);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_TRUE(frames[0].crc_verified);
  EXPECT_EQ(parser.crc_errors(), 1u);
  EXPECT_EQ(parser.bytes_discarded(), 40u);
}

TEST(FrameParserCrc, EveryKnownFrameInFixturePassesCrc) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  FrameParser parser;
  int verified = 0;
  for (const auto &datagram : *datagrams) {
    for (const auto &frame : parser.feed(datagram.payload)) {
      verified += frame.crc_verified ? 1 : 0;
    }
  }
  EXPECT_EQ(parser.crc_errors(), 0u);
  EXPECT_EQ(verified, 480);
}

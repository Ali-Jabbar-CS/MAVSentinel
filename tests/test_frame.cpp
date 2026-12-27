#include <gtest/gtest.h>
#include <mavsentinel/frame.hpp>
#include <mavsentinel/pcap.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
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

TEST(FrameParser, ParsesSingleFrameHeader) {
  FrameParser parser;
  const auto frames = parser.feed(kAttitudeFrame);
  ASSERT_EQ(frames.size(), 1u);
  EXPECT_EQ(frames[0].seq, 221);
  EXPECT_EQ(frames[0].sysid, 1);
  EXPECT_EQ(frames[0].compid, 1);
  EXPECT_EQ(frames[0].msgid, 30u);
  EXPECT_EQ(frames[0].payload.size(), 28u);
  EXPECT_EQ(frames[0].checksum, 0xaa04);
  EXPECT_FALSE(frames[0].is_signed());
}

TEST(FrameParser, SkipsGarbageBeforeFrame) {
  std::vector<std::uint8_t> bytes{0x00, 0x13, 0x37};
  bytes.insert(bytes.end(), kAttitudeFrame.begin(), kAttitudeFrame.end());
  FrameParser parser;
  EXPECT_EQ(parser.feed(bytes).size(), 1u);
  EXPECT_EQ(parser.bytes_discarded(), 3u);
}

TEST(FrameParser, WaitsForRestOfSplitFrame) {
  const std::span all{kAttitudeFrame};
  FrameParser parser;
  EXPECT_TRUE(parser.feed(all.first(15)).empty());
  EXPECT_EQ(parser.feed(all.subspan(15)).size(), 1u);
}

TEST(FrameParser, ParsesBackToBackFrames) {
  std::vector<std::uint8_t> bytes = kAttitudeFrame;
  bytes.insert(bytes.end(), kAttitudeFrame.begin(), kAttitudeFrame.end());
  FrameParser parser;
  EXPECT_EQ(parser.feed(bytes).size(), 2u);
}

TEST(FrameParser, MatchesReadmeCountsForFixture) {
  const auto datagrams = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(datagrams.has_value()) << datagrams.error();

  FrameParser parser;
  std::map<std::uint32_t, int> counts;
  int total = 0;
  for (const auto &datagram : *datagrams) {
    for (const auto &frame : parser.feed(datagram.payload)) {
      ++counts[frame.msgid];
      ++total;
    }
  }

  EXPECT_EQ(total, 500);
  EXPECT_EQ(parser.bytes_discarded(), 0u);
  EXPECT_EQ(counts[30], 67);
  EXPECT_EQ(counts[36], 66);
  EXPECT_EQ(counts[24], 7);
  EXPECT_EQ(counts[0], 1);
}

#include <gtest/gtest.h>
#include <mavsentinel/pcap.hpp>

#include <filesystem>

namespace {

const std::filesystem::path kFixture =
    std::filesystem::path{MAVSENTINEL_TEST_DATA_DIR} / "sih_idle.pcap";

} // namespace

TEST(Pcap, ReadsEveryDatagramInFixture) {
  const auto result = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(result.has_value()) << result.error();
  EXPECT_EQ(result->size(), 500u);
}

TEST(Pcap, EveryDatagramIsMavlinkFromPx4ToGroundStation) {
  const auto result = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(result.has_value()) << result.error();
  for (const auto &datagram : *result) {
    EXPECT_EQ(datagram.src_port, 18570);
    EXPECT_EQ(datagram.dst_port, 14550);
    ASSERT_FALSE(datagram.payload.empty());
    EXPECT_EQ(datagram.payload.front(), 0xfd);
  }
}

TEST(Pcap, CaptureSpansAboutOnePointFourSeconds) {
  const auto result = mavsentinel::read_pcap_udp(kFixture);
  ASSERT_TRUE(result.has_value()) << result.error();
  const auto span_us =
      result->back().timestamp_us - result->front().timestamp_us;
  EXPECT_NEAR(static_cast<double>(span_us), 1'390'000.0, 10'000.0);
}

TEST(Pcap, MissingFileReturnsError) {
  const auto result = mavsentinel::read_pcap_udp("does/not/exist.pcap");
  EXPECT_FALSE(result.has_value());
}

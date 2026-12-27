#include <gtest/gtest.h>
#include <mavsentinel/endian.hpp>

#include <array>
#include <cstdint>
#include <span>

using mavsentinel::read_le;
using mavsentinel::read_le_float;

TEST(Endian, ReadsUint16) {
  const std::array<std::uint8_t, 2> bytes{0x34, 0x12};
  EXPECT_EQ(read_le<std::uint16_t>(bytes), 0x1234);
}

TEST(Endian, ReadsNegativeInt32) {
  const std::array<std::uint8_t, 4> bytes{0xff, 0xff, 0xff, 0xff};
  EXPECT_EQ(read_le<std::int32_t>(bytes), -1);
}

TEST(Endian, ReadsUint64) {
  const std::array<std::uint8_t, 8> bytes{0x01, 0, 0, 0, 0, 0, 0, 0x80};
  EXPECT_EQ(read_le<std::uint64_t>(bytes), 0x8000000000000001ull);
}

TEST(Endian, ReadsAttitudeRollFromCapture) {
  const std::array<std::uint8_t, 4> bytes{0xa3, 0xcd, 0x21, 0xbb};
  EXPECT_FLOAT_EQ(read_le_float(bytes), -0.0024689219f);
}

TEST(Endian, ReadsGlobalPositionFromCapture) {
  const std::array<std::uint8_t, 12> payload{
      0x5c, 0x4b, 0x04, 0x00, 0x56, 0x52, 0x40, 0x1c, 0x41, 0xf4, 0x17, 0x05,
  };
  const std::span bytes{payload};

  EXPECT_EQ(read_le<std::uint32_t>(bytes.subspan<0, 4>()), 281436u);
  EXPECT_EQ(read_le<std::int32_t>(bytes.subspan<4, 4>()), 473977430);
  EXPECT_EQ(read_le<std::int32_t>(bytes.subspan<8, 4>()), 85455937);
}

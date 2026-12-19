#include <gtest/gtest.h>
#include <mavsentinel/version.hpp>

TEST(Version, ReturnsCurrentVersion) {
  EXPECT_EQ(mavsentinel::version(), "0.1.0");
}

#include <gtest/gtest.h>
#include <mavsentinel/version.hpp>

#include <string_view>

using namespace std::string_view_literals;

TEST(Version, ReturnsCurrentVersion) {
  EXPECT_EQ(mavsentinel::version(), "0.1.0"sv);
}

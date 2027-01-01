#include <gtest/gtest.h>
#include <mavsentinel/link_health.hpp>

#include <cstdint>

using mavsentinel::LinkHealth;
using mavsentinel::LinkState;

namespace {

constexpr std::uint64_t kMs = 1'000;

std::uint64_t run(LinkHealth &health, std::uint64_t start_us, int frames,
                  int lose_one_in) {
  std::uint64_t now = start_us;
  for (int i = 1; i <= frames; ++i) {
    now += 10 * kMs;
    const bool lost = lose_one_in > 0 && i % lose_one_in == 0;
    health.record(lost ? 1 : 0, now);
  }
  return now;
}

} // namespace

TEST(LinkHealth, WaitsUntilTheFirstFrame) {
  LinkHealth health;
  health.update(10'000 * kMs);
  EXPECT_EQ(health.state(), LinkState::Waiting);
  health.record(0, 10'001 * kMs);
  EXPECT_EQ(health.state(), LinkState::Good);
}

TEST(LinkHealth, SmallLossStaysGood) {
  LinkHealth health;
  run(health, 0, 400, 50);
  EXPECT_EQ(health.state(), LinkState::Good);
  EXPECT_NEAR(health.loss_percent(), 2.0, 0.5);
}

TEST(LinkHealth, HeavyLossDegradesThenRecovers) {
  LinkHealth health;
  std::uint64_t now = run(health, 0, 400, 5);
  EXPECT_EQ(health.state(), LinkState::Degraded);
  EXPECT_NEAR(health.loss_percent(), 16.7, 1.0);
  run(health, now, 400, 0);
  EXPECT_EQ(health.state(), LinkState::Good);
}

TEST(LinkHealth, LossBetweenThresholdsKeepsTheCurrentState) {
  LinkHealth good;
  run(good, 0, 400, 30);
  EXPECT_EQ(good.state(), LinkState::Good);

  LinkHealth degraded;
  const std::uint64_t now = run(degraded, 0, 400, 5);
  run(degraded, now, 400, 30);
  EXPECT_EQ(degraded.state(), LinkState::Degraded);
}

TEST(LinkHealth, SilenceGoesThroughDegradedToLost) {
  LinkHealth health;
  const std::uint64_t now = run(health, 0, 100, 0);
  health.update(now + 600 * kMs);
  EXPECT_EQ(health.state(), LinkState::Degraded);
  health.update(now + 2'100 * kMs);
  EXPECT_EQ(health.state(), LinkState::Lost);
}

TEST(LinkHealth, LostLinkMustProveItselfBeforeGood) {
  LinkHealth health;
  std::uint64_t now = run(health, 0, 100, 0);
  health.update(now + 600 * kMs);
  health.update(now + 2'100 * kMs);
  now = run(health, now + 5'000 * kMs, 50, 0);
  EXPECT_EQ(health.state(), LinkState::Degraded);
  run(health, now, 100, 0);
  EXPECT_EQ(health.state(), LinkState::Good);
}

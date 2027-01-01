#pragma once

#include <mavsentinel/ground_station.hpp>

#include <imgui.h>

#include <cstdint>

struct Theme {
  ImU32 background{};
  ImU32 panel{};
  ImU32 grid{};
  ImU32 text{};
  ImU32 muted{};
  ImU32 accent{};
  ImU32 good{};
  ImU32 warn{};
  ImU32 bad{};
  ImU32 sky{};
  ImU32 ground{};
};

void draw_dashboard(const mavsentinel::GroundStation &station,
                    std::uint64_t now_us, const Theme &theme);

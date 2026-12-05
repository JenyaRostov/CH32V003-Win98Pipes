#pragma once
#include "fixed_point.hpp"
#include "pipes_screensaver.hpp"
#include "utils.hpp"
#include "assert_configs.hpp"
constexpr i32 ScreenSaverWidth = 160;
constexpr i32 ScreenSaveHeight = 128;
constexpr i32 FPSize = 14;
using FP = FixedPoint<FPSize>;
using ScreensaverT = PipesScreensaver<
    FPSize,
    AssertConfigs::kFixedPointAssert,
    10,
    10,
    10,
    FP::fromFloat(16),
    ScreenSaverWidth,
    ScreenSaveHeight,
    4,
    CompactProjection<FPSize>::create(
        FP::fromInt(1),
        FP::fromInt(1),
        FP::fromFloat(0.5),
        FP::fromInt(100),
        FP::fromFloat(0.8)
    )>;

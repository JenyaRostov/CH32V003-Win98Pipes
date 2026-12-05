#pragma once
#include "assert_configs.hpp"
#include "fixed_point.hpp"
#include "pipes_screensaver.hpp"
#include "utils.hpp"
namespace ScreensaverConfig {
constexpr i32 kScreenSaverWidth = 160;
constexpr i32 kScreenSaverHeight = 128;
constexpr i32 kFPSize = 14;
constexpr i32 kPipeAmount = 4;
} // namespace ScreensaverConfig
using FP = FixedPoint<ScreensaverConfig::kFPSize>;
using ScreensaverT = PipesScreensaver<
    ScreensaverConfig::kFPSize,
    AssertConfigs::kFixedPointAssert,
    10,
    10,
    10,
    FP::fromFloat(16),
    ScreensaverConfig::kScreenSaverWidth,
    ScreensaverConfig::kScreenSaverHeight,
    ScreensaverConfig::kPipeAmount,
    CompactProjection<
        ScreensaverConfig::kFPSize>::create(FP::fromInt(1), FP::fromInt(1), FP::fromFloat(0.5), FP::fromInt(100), FP::fromFloat(0.8))>;

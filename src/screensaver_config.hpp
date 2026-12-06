#pragma once
#include "assert_configs.hpp"
#include "fixed_point.hpp"
#include "pipes_screensaver.hpp"
#include "utils.hpp"
namespace ScreensaverConfig {
constexpr i32 kScreenSaverWidth = 160; //size of the actual screen
constexpr i32 kScreenSaverHeight = 128;
constexpr i32 kFPSize = 14; //fixed-point fractional part size in bits
constexpr i32 kPipeAmount = 4;
} // namespace ScreensaverConfig
//Keep in mind that its necessary to rerun generate_pipe_tiles target after changing most of these settings
using FP = FixedPoint<ScreensaverConfig::kFPSize>;
using ScreensaverT = PipesScreensaver<
    ScreensaverConfig::kFPSize,
    AssertConfigs::kFixedPointAssert,
    10, //grid width
    10, //grid height
    10, //grid depth
    FP::fromFloat(16), //Z distance of the camera from the grid (higher - further away)
    ScreensaverConfig::kScreenSaverWidth,
    ScreensaverConfig::kScreenSaverHeight,
    ScreensaverConfig::kPipeAmount,
    CompactProjection<
        ScreensaverConfig::kFPSize>::create(FP::fromInt(1), FP::fromInt(1), FP::fromFloat(0.5), FP::fromInt(100), FP::fromFloat(0.8))>;

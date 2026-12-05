#include "compact_projection.hpp"
#include "screensaver_config.hpp"
#include <algorithm>
#include <array>
#include <utility>

template <u32 F, bool C, u8 W, u8 H, u8 D, FixedPoint<F, C> Offset, u32 VW, u32 VH, u32 PipeCount, CompactProjection<F> Proj>
constinit const typename PipesScreensaver<F, C, W, H, D, Offset, VW, VH, PipeCount, Proj>::GridMetadata
    PipesScreensaver<F, C, W, H, D, Offset, VW, VH, PipeCount, Proj>::kGridMetadata = []<auto... I>(std::index_sequence<I...>) {
        constexpr u32 cells[] = {measuredCellTile<I>...};
        return calculateGridCellTileArea(Proj, cells);
    }(std::make_index_sequence<static_cast<u32>(W) * H * D>{});

namespace {}
template const ScreensaverT::GridMetadata ScreensaverT::kGridMetadata;

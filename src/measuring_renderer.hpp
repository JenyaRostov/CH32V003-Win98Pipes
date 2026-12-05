#pragma once
#include "utils.hpp"
#include <limits>
template <u32 ViewportWidth, u32 ViewportHeight>
class MeasuringRenderer {
public:
    i32 minX = std::numeric_limits<i32>::max();
    i32 minY = std::numeric_limits<i32>::max();
    i32 maxX = 0; // both exclusive
    i32 maxY = 0;

    constexpr void fill(const i32 x, const i32 y, const i32 count, const u16) {
        if (count <= 0 || y < 0 || y >= static_cast<i32>(ViewportHeight))
            return;
        const i32 left = std::max<i32>(0, x);
        const i32 right = static_cast<i32>(std::min<i64>(ViewportWidth, static_cast<i64>(x) + count));
        if (left >= right)
            return;
        minX = std::min(minX, left);
        minY = std::min(minY, y);
        maxX = std::max(maxX, right);
        maxY = std::max(maxY, y + 1);
    }

    constexpr void setPixel(const i32 x, const i32 y, const u16 color) { fill(x, y, 1, color); }
};
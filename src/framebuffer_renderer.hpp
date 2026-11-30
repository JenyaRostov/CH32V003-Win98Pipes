#pragma once
#include "utils.hpp"

template <u32 ViewportWidth, u32 ViewportHeight>
class FramebufferRenderer {
public:

    constexpr void fill(const i32 x, const i32 y, const i32 count, const u16 color) {
        //todo: clamp
        //std::fill_n(&frameBuffer[y * ViewportWidth + x], count, color);
    }

    constexpr void setPixel(const i32 x, const i32 y, const u16 color) {
        /*if (x < 0 || x >= ViewportWidth || y < 0 || y >= ViewportHeight) {
            return;
        }
        frameBuffer[y * ViewportWidth + x] = color;*/
    }
private:
    //std::vector<u16>& frameBuffer;
};
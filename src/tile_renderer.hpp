#pragma once
#include "utils.hpp"
enum class TileRendererMode {
    FillingBG,
    FillingFG,
    FillingWork
};
template <u32 ViewportWidth, u32 ViewportHeight, u32 TileArea, typename ScreensaverT>
class TileRenderer {
    using TileT = std::array<u16, TileArea>;
    using TileHelperT = std::array<u8, TileArea / 8 + 1>;

public:
    TileRenderer(TileT& tileData, TileHelperT& tileHelperData,
    //TileRenderer(
        const u32 tileLeft,
        const u32 tileTop,
        const u32 tileRight,
        const u32 tileBottom)
        : tileData(tileData), tileHelperData(tileHelperData), tileLeft(tileLeft), tileTop(tileTop), tileRight(tileRight),
        //: tileLeft(tileLeft), tileTop(tileTop), tileRight(tileRight),
          tileBottom(tileBottom), tileWidth(tileRight - tileLeft), tileHeight(tileBottom - tileTop) {}

    //TODO: empty the tileData
    void setMode(const TileRendererMode mode) {
        currentMode = mode;
    }

    [[NO_INLINE_ATTR]]
    constexpr void fill(const i32 x, const i32 y, const i32 count, const u16 color) {
        for (i32 i = 0; i < count; ++i) {
            setPixel(x + i, y, color);
        }
    }

    [[NO_INLINE_ATTR]]
    constexpr void setPixel(const i32 x, const i32 y, const u16 color) {
        const u32 localX = static_cast<u32>(x - tileLeft);
        const u32 localY = static_cast<u32>(y - tileTop);
        if (localX >= tileWidth || localY >= tileHeight) {
            return;
        }
        if (currentMode == TileRendererMode::FillingFG) {
            setPixelFg(localX, localY);
        }
        const bool canFill = currentMode == TileRendererMode::FillingWork ? !isPixelFg(localX, localY) : true;
        if (canFill) {
            tileData[localY * tileWidth + localX] = color;
            //ScreensaverT::workTile[localY * tileWidth + localX] = color;
        }
    }

private:
    bool isPixelFg(const u32 x, const u32 y) const {
        const u32 rawArrIndex = y * tileWidth + x;
        const u32 actualArrIndex = rawArrIndex / 8;
        const u32 bitIndex = rawArrIndex % 8;
        return tileHelperData[actualArrIndex] & (1 << bitIndex);
        //return ScreensaverT::workTileFgBgHelper[actualArrIndex] & (1 << bitIndex);
    }

    void setPixelFg(const u32 x, const u32 y) {
        const u32 rawArrIndex = y * tileWidth + x;
        const u32 actualArrIndex = rawArrIndex / 8;
        const u32 bitIndex = rawArrIndex % 8;
        tileHelperData[actualArrIndex] |= (1 << bitIndex);
        //ScreensaverT::workTileFgBgHelper[actualArrIndex] |= (1 << bitIndex);
    }
    TileT& tileData;
    TileHelperT& tileHelperData; // stores 1 where pixel is fg for the working tile, 0 otherwise
    u32 tileLeft, tileTop, tileRight, tileBottom, tileWidth, tileHeight;
    TileRendererMode currentMode = TileRendererMode::FillingBG;
};
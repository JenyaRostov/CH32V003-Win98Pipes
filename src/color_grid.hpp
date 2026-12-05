#pragma once
#pragma once
#include "utils.hpp"
#include "vec.hpp"

template <u8 Width, u8 Height, u8 Depth>
class ColorGrid {
public:
    [[NO_INLINE_ATTR]]
    void setNodeColorIndex(const u32 x, const u32 y, const u32 z, const u8 colorIndex) {
        const u32 seqIndex = (x + Width * y + Width * Height * z) * nodeBitSize;
        const u32 byteIndex = seqIndex >> 3;
        const u32 bitIndex = seqIndex & 7;
        u16 containingShort = grid[byteIndex] | (grid[byteIndex + 1] << 8);
        containingShort &= ~(static_cast<u16>((1 << nodeBitSize) - 1) << bitIndex);
        containingShort |= static_cast<u16>(colorIndex) << bitIndex;
        grid[byteIndex] = containingShort & 0xFF;
        grid[byteIndex + 1] = containingShort >> 8;
    }

    void setNodeColorIndex(const FastIVec3& pos, const u8 colorIndex) { setNodeColorIndex(pos.x, pos.y, pos.z, colorIndex); }

    u8 getNodeColorIndex(const u32 x, const u32 y, const u32 z) const {
        const u32 seqIndex = (x + Width * y + Width * Height * z) * nodeBitSize;
        const u32 byteIndex = seqIndex >> 3;
        const u32 bitIndex = seqIndex & 7;
        const u16 containingShort = grid[byteIndex] | (grid[byteIndex + 1] << 8);
        return static_cast<u8>((containingShort >> bitIndex) & ((1 << nodeBitSize) - 1));
    }

    u8 getNodeColorIndex(const FastIVec3& pos) const { return getNodeColorIndex(pos.x, pos.y, pos.z); }

    void reset() { grid.fill(0); }

    static constexpr u16 posToCoord(const u32 x, const u32 y, const u32 z) { return (x + Width * y + Width * Height * z); }

    static constexpr IVec3<u8> coordToPos(const u16 gridCoord) {
        // todo: lookup table?
        return {
            .x = static_cast<u8>(gridCoord % Width),
            .y = static_cast<u8>(gridCoord / Width % Height),
            .z = static_cast<u8>(gridCoord / (Width * Height))
        };
    }

private:
    static constexpr u8 nodeBitSize = 3;
    static constexpr u32 totalBits = static_cast<u32>(Width) * Height * Depth * nodeBitSize;
    static constexpr u32 gridByteSize = (totalBits + 7) / 8;
    std::array<u8, gridByteSize + 2> grid{};
};
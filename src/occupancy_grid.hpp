#pragma once
#include "node_type.hpp"
#include "utils.hpp"
#include "vec.hpp"

#include <array>
template <u8 Width, u8 Height, u8 Depth>
class OccupancyGrid {
public:
    [[NO_INLINE_ATTR]]
    void setNodeType(const u32 x, const u32 y, const u32 z, const NodeType nodeType) {
        const u32 seqIndex = (x + Width * y + Width * Height * z) * nodeBitSize;
        const u32 byteIndex = seqIndex >> 3;
        const u32 bitIndex = seqIndex & 7;
        u16 containingShort = grid[byteIndex] | (grid[byteIndex + 1] << 8);
        containingShort &= ~(static_cast<u16>((1 << nodeBitSize) - 1) << bitIndex);
        containingShort |= static_cast<u16>(nodeType) << bitIndex;
        grid[byteIndex] = containingShort & 0xFF;
        grid[byteIndex + 1] = containingShort >> 8;
    }

    void setNodeType(const FastIVec3& pos, const NodeType nodeType) { setNodeType(pos.x, pos.y, pos.z, nodeType); }

    [[NO_INLINE_ATTR]]
    NodeType getNodeType(const u32 x, const u32 y, const u32 z) const {
        const u32 seqIndex = (x + Width * y + Width * Height * z) * nodeBitSize;
        const u32 byteIndex = seqIndex >> 3;
        const u32 bitIndex = seqIndex & 7;
        const u16 containingShort = grid[byteIndex] | (grid[byteIndex + 1] << 8);
        return static_cast<NodeType>((containingShort >> bitIndex) & ((1 << nodeBitSize) - 1));
    }

    bool isNodeEmpty(const u32 x, const u32 y, const u32 z) const { return getNodeType(x, y, z) == NodeType::None; }

    bool isNodeEmpty(const FastIVec3& pos) const { return getNodeType(pos.x, pos.y, pos.z) == NodeType::None; }

    void reset() { grid.fill(0); }
    static constexpr u16 posToCoord(const u32 x, const u32 y, const u32 z) { return (x + Width * y + Width * Height * z); }

    static constexpr u16 posToCoordForMetadata(const u8 y, const u8 z) { return (y + Height * z); }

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
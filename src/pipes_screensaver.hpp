#pragma once
#include "color_grid.hpp"
#include "measuring_renderer.hpp"
#include "occupancy_grid.hpp"
#include "random.hpp"
#include "renderer.hpp"
#include "tile_renderer.hpp"
#include "utils.hpp"
#include <algorithm>
#include <array>
enum class PipeState : u8 { None, Starting, Moving, Extruding, Finished };
struct PipeInfo {
    PipeState state;
    FastIVec3 pos;
    FastIVec3 dir;
    u16 color;
    u8 currentExtrusionState{0}; //[0, 4) (25% per step)
    u8 colorIndex;
    u8 stepsSinceRotation{};
};

// Camera rotation after restart is unsupported for now and might be added in the future!
template <
    u32 FPSize,
    bool Checked,
    u8 Width,
    u8 Height,
    u8 Depth,
    FixedPoint<FPSize, Checked> ZOffsetFromCamera,
    u32 ViewportWidth,
    u32 ViewportHeight,
    u32 PipesCount,
    CompactProjection<FPSize> Projection>
class PipesScreensaver {
    static_assert(PipesCount <= 4, "Only 4 pipes are supported");
public:
#include "pipe_metadata_gen/tile_size.inc"
private:
    using FP = FixedPoint<FPSize>;
    using Vec3 = Vec3<FPSize>;
    using Vec2 = Vec2<FPSize>;
    using IVec3 = IVec3<i8>;
    constexpr static FastIVec3 kZeroVec = FastIVec3::zero();
    static constexpr double kChanceToRotate = 0.1;
    static constexpr FP kGridCellSize = FP::fromInt(4); // in all dimensions
    //TODO: add 4 more colors via a runtime switch that flips between 1/0 depending on seed
    constexpr static std::array<u16, 8> kPipeColors = {
        Renderer::packRgb565(0xFF222200), // Crimson Red
        Renderer::packRgb565(0xFFEE0000), // Electric Yellow / Gold
        Renderer::packRgb565(0x22EE4400), // Emerald Green
        Renderer::packRgb565(0x00DDDD00), // Bright Cyan
        Renderer::packRgb565(0x2266FF00), // Electric Blue
        Renderer::packRgb565(0x9933FF00), // Royal Violet
        Renderer::packRgb565(0xFF22AA00), // Hot Pink / Magenta
        Renderer::packRgb565(0xC8D0D800), // Metallic Silver
    };
    //putting them here and not at the bottom so its easier to find
    static inline std::array<u8, kPipeColors.size()> colorIndices = []() {
        std::array<u8, kPipeColors.size()> result;
        for (int i = 0; i < kPipeColors.size(); i++) {
            result[i] = i;
        }
        return result;
    }();
    static inline u8 remainingColorIndices = kPipeColors.size();
    constexpr static u8 kMaxAnimationState = 3;
public:
    using FlushFunc = void (*)(const u8* tile, u32 left, u32 right, u32 top, u32 bottom, u32 width, u32 height, u32 area);
    static void setFlushFunction(const FlushFunc flushFunc) {
        flushFunction = flushFunc;
    }
    // Starts a pipe at the given coordinates and immediately renders it
    [[NO_INLINE_ATTR]] //to save stack space
    static void setPipeCoords(const u32 pipeIndex, const u8 x, const u8 y, const u8 z) {
        if (pipeIndex >= PipesCount) {
            return;
        }
        u8 colorIndex;
        const u16 color = getRandomPipeColor(colorIndex);
        grid.setNodeType(x, y, z, NodeType::SphereJoint);
        colorGrid.setNodeColorIndex(x, y, z, colorIndex);

        pipes[pipeIndex].state = PipeState::Starting;
        pipes[pipeIndex].pos = {x, y, z};
        pipes[pipeIndex].color = color;
        pipes[pipeIndex].colorIndex = colorIndex;
        FastIVec3 dir = getRandomDirection();
        //so if we spawn at say 8 8 1 in a 10 10 10 grid we don't do a double turn if we go right for example
        if (x <= 1 && dir.x == -1) {
            dir.x = 1;
        }
        if (x >= Width - 2 && dir.x == 1) {
            dir.x = -1;
        }
        if (y <= 1 && dir.y == -1) {
            dir.y = 1;
        }
        if (y >= Height - 2 && dir.y == 1) {
            dir.y = -1;
        }
        if (z <= 1 && dir.z == -1) {
            dir.z = 1;
        }
        if (z >= Depth - 2 && dir.z == 1) {
            dir.z = -1;
        }
        pipes[pipeIndex].dir = dir;
        const FastIVec3 pos = FastIVec3::fromInts(x,y,z);
        renderCell(pipes[pipeIndex], NodeType::SphereJoint);
    }

    [[NO_INLINE_ATTR]] //to save stack space
    static void step() {

#ifdef SIMULATOR
        printf("Stepping for pipe %d\n", pipes[0].state);
#endif
        const auto advancePipe = [&](PipeInfo& info, const FastIVec3& newPos) {
            info.stepsSinceRotation++;
            info.pos = newPos;
            const NodeType type = getAdvanceStraightNodeType(info.dir);
            grid.setNodeType(info.pos.x, info.pos.y, info.pos.z, type);
            info.state = PipeState::Extruding;
            info.currentExtrusionState = 0;
        };
        //TODO: sort the pipes by dist
        for (PipeInfo& pipe : pipes) {

            switch (pipe.state) {
            case PipeState::None: {
                break;
            }
            case PipeState::Starting: {
                pipe.state = PipeState::Moving;
                advancePipe(pipe, pipe.pos + pipe.dir);
                break;
            }
            case PipeState::Extruding: {
                const NodeType type = getAdvanceStraightNodeType(pipe.dir);
                renderCell(pipe, type);
                ++pipe.currentExtrusionState;
                if (pipe.currentExtrusionState > kMaxAnimationState) {
                    pipe.state = PipeState::Moving;
                    pipe.currentExtrusionState = 0;
                    goto Moving;
                }
                break;
            }
            case PipeState::Moving: {
                Moving:
                performMove(pipe);
                break;
            }
            default:
                break;
            }
        }
    }
private:
    //returns true if need to call renderCell
    [[NO_INLINE_ATTR]]
    static bool getNextPipePos(FastIVec3& ret, PipeInfo& pipe, bool& advanceToNext) {
        const auto checkPipeAdvanceHitSomething = [&](const FastIVec3& curPos, const FastIVec3& dir) {
            const auto [x, y, z] = curPos + dir;
            if (x < Width && x >= 0 && y < Height && y >= 0 && z < Depth && z >= 0 && grid.isNodeEmpty(x, y, z)) {
                return false;
            }
            return true;
        };
        const FastIVec3 nextPos = pipe.pos + pipe.dir;
        const bool willHitWallAfterNextStep = checkPipeAdvanceHitSomething(nextPos, pipe.dir);
        const bool hitsInFront = !grid.isNodeEmpty(nextPos);
        //enforce at least 1 straight segment before rotations
        if ((willHitWallAfterNextStep || Random::chance<kChanceToRotate>() || hitsInFront) && pipe.stepsSinceRotation > 0) {
            const auto newDirections = getRandomPermutationPossibleDirections(pipe.dir);
            for (const auto& newDir : newDirections) {
                FastIVec3 newPos = hitsInFront ? pipe.pos + newDir : nextPos + newDir;
                if (newPos.x < 0 || newPos.y < 0 || newPos.z < 0 || newPos.x >= Width || newPos.y >= Height || newPos.z >= Depth) {
                    continue;
                }

                if (grid.isNodeEmpty(newPos)) {
                    //Check if turning to that direction would create a double rotation (two rotations in a row)
                    if (checkPipeAdvanceHitSomething(newPos, newDir)) {
                        continue;
                    }
                    pipe.dir = newDir;
                    grid.setNodeType(hitsInFront ? pipe.pos : nextPos, NodeType::SphereJoint);
                    if (!hitsInFront) {
                        pipe.pos = nextPos;
                    }
                    ret = newPos;
                    advanceToNext = true;
                    return true;
                }
            }

            pipe.state = PipeState::None;
            grid.setNodeType(pipe.pos, NodeType::SphereJoint);
            advanceToNext = false;
            return true;
        } else {
            ret = nextPos;
            advanceToNext = true;
            return false;
        }
    }
    [[NO_INLINE_ATTR]]
    static void performMove(PipeInfo& pipe) {
        const auto advancePipe = [&](PipeInfo& info, const FastIVec3& newPos) {
            info.stepsSinceRotation++;
            info.pos = newPos;
            const NodeType type = getAdvanceStraightNodeType(info.dir);
            grid.setNodeType(info.pos.x, info.pos.y, info.pos.z, type);
            info.state = PipeState::Extruding;
            info.currentExtrusionState = 0;
        };
        FastIVec3 nextPos;
        bool advanceToNext = false;
        if (getNextPipePos(nextPos, pipe, advanceToNext)) {
            renderCell(pipe, NodeType::SphereJoint);
            pipe.stepsSinceRotation = 0;
        }
        if (advanceToNext) {
            advancePipe(pipe, nextPos);
        }
    }
    constexpr static std::array<Vec3, 4> kLeftToRightOffsetFrames = {
        Vec3::fromInts(-1, 0, 0),
        Vec3::fromInts(0, 0, 0),
        Vec3::fromInts(1, 0, 0),
        Vec3::fromFloats(2.1, 0, 0),
    };
    constexpr static std::array<Vec3, 4> kTopToBottomOffsetFrames = {
        Vec3::fromInts(0, -1, 0),
        Vec3::fromInts(0, 0, 0),
        Vec3::fromInts(0, 1, 0),
        Vec3::fromFloats(0, 2, 0),
    };
    constexpr static std::array<Vec3, 4> kFrontToBackOffsetFrames = {
        Vec3::fromInts(0, 0, -1),
        Vec3::fromInts(0, 0, 0),
        Vec3::fromInts(0, 0, 1),
        Vec3::fromFloats(0, 0, 2.6f),
    };

    template <typename RenderT, bool Shaded>
    static constexpr void
    drawNode(RenderT& renderer, const NodeType type, const FastIVec3& pos, const u8 straightSegmentAnimationState, const FastIVec3& segmentDirection, const u8 colorIndex) {
        constexpr FP straightSegmentRadius = FP::fromFloat(0.5);
        constexpr Vec3 LightPos = Vec3::fromInts(0, 0, 0);
        const Vec3 worldPos = gridToWorld(pos);
        Vec3 start = worldPos;
        Vec3 end = worldPos;

        switch (type) {
        case NodeType::SphereJoint: {
            Renderer::renderImposterSphere<RenderT, FPSize, ViewportWidth, ViewportHeight, LightPos, Shaded>(
                renderer,
                worldPos,
                FP::fromInt(2),
                Projection,
                colorIndex
            );
            break;
        }
        case NodeType::LeftToRight: {
            if (segmentDirection.x > 0) {
                end += kLeftToRightOffsetFrames[straightSegmentAnimationState];
                start -= Vec3::fromFloats(2.1, 0, 0);
            } else {
                end += Vec3::fromInts(2, 0, 0);
                start -= kLeftToRightOffsetFrames[straightSegmentAnimationState];
            }
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, LightPos, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                FP::fromFloat(1.5),
                colorIndex
            );
            break;
        }
        case NodeType::FrontToBack: {
            if (segmentDirection.z > 0) {
                end += kFrontToBackOffsetFrames[straightSegmentAnimationState];
                start -= Vec3::fromFloats(0, 0, 2.6f);
            } else {
                end += Vec3::fromFloats(0, 0, 2.2f);
                start -= kFrontToBackOffsetFrames[straightSegmentAnimationState];
            }
            if (end.z == FP::fromFloat(2.6f)) {
                end.z = FP::fromFloat(2.2f); //a bit of a dirty hack but whatevs
            }
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, LightPos, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                FP::fromInt(0),
                colorIndex
            );
            break;
        }
        case NodeType::TopToBottom: {
            //flipped since y+ is up (start must be > end)
            if (segmentDirection.y > 0) {
                end -= kTopToBottomOffsetFrames[straightSegmentAnimationState];
                start += Vec3::fromInts(0, 2, 0);
            } else {
                end -= Vec3::fromInts(0, 2, 0);
                start += kTopToBottomOffsetFrames[straightSegmentAnimationState];
            }
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, LightPos, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                FP::fromInt(0),
                colorIndex
            );
            break;
        }
        default:
            break;
        }
    }

    struct RenderData {
        using RenderT = TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>;
        RenderT* renderer;
        const FastIVec3& pos;
    };
    [[NO_INLINE_ATTR]]
    static void gridRenderer(RenderData* ctx, const FastIVec3& pos, const bool isFg) {
        const NodeType nodeType = grid.getNodeType(pos.x, pos.y, pos.z);
        if (nodeType == NodeType::None) {
            return;
        }
        if (isFg) {
            ctx->renderer->setMode(TileRendererMode::FillingFG);
        }
        u8 animationState = kMaxAnimationState; // full
        FastIVec3 segmentDir = FastIVec3::zero();
        //check if we have any pipes that are currently drawing in that position
        for (const auto& pipe : pipes) {
            if (pipe.pos == pos) {
                animationState = pipe.currentExtrusionState;
                segmentDir = pipe.dir;
                break;
            }
        }
        drawNode<typename RenderData::RenderT, true>(*ctx->renderer, nodeType, pos, animationState,  segmentDir, colorGrid.getNodeColorIndex(pos));

    };
    //TODO: In Renderer check if pixel is writable - if not DO NOT compute Shading
    [[NO_INLINE_ATTR]]
    static void renderNodeFgBg(const FastIVec3& pos) {
        typename RenderData::RenderT renderer = createTileRenderer(pos);
        RenderData data{.renderer = &renderer, .pos = pos};
        /*constexpr GridCellVisitedCallback gridRenderer = [](void* ctx, const IVec3& pos, const bool isFg) {
            auto data = static_cast<RenderData*>(ctx);
            if (grid.isNodeEmpty(pos)) {
                return;
            }
            if (isFg) {
                data->renderer.setMode(TileRendererMode::FillingFG);
            }
            u8 animationState = kMaxAnimationState; // full
            IVec3 segmentDir = IVec3::zero();
            //check if we have any pipes that are currently drawing in that position
            for (const auto& pipe : pipes) {
                if (pipe.pos == pos) {
                    animationState = pipe.currentExtrusionState;
                    segmentDir = pipe.dir;
                    break;
                }
            }
            drawNode<decltype(data->renderer), true>(data->renderer, grid.getNodeType(pos.x, pos.y, pos.z), pos, animationState,  segmentDir, getPipeColorFromIndex(colorGrid.getNodeColorIndex(pos)));

        };*/
        traceCubes<gridRenderer>(Vec3::fromInts(0, 0, 0), pos, &data);
    }

    [[NO_INLINE_ATTR]]
    static void renderCell(const PipeInfo& pipe, const NodeType type) {
        renderNodeFgBg(pipe.pos);
        const auto renderNodeLocal = [](const PipeInfo& pipe, const NodeType type) __attribute__((noinline)) {
            auto renderer = createTileRenderer<false>(pipe.pos);
            renderer.setMode(TileRendererMode::FillingWork);
            drawNode<decltype(renderer), true>(renderer, type, pipe.pos, pipe.currentExtrusionState, pipe.dir, pipe.colorIndex);
            colorGrid.setNodeColorIndex(pipe.pos, pipe.colorIndex);
        };
        renderNodeLocal(pipe, type);
        flush();
    }

    /*static void drawToFB(FramebufferRenderer<ViewportWidth, ViewportHeight>& renderer) {
        const i32 tileHeight = latestTileMetadata.bottom - latestTileMetadata.top;
        const i32 tileWidth = latestTileMetadata.right - latestTileMetadata.left;
        for (int y = 0; y < tileHeight; ++y) {
            for (int x = 0; x < tileWidth; ++x) {
                renderer.setPixel(x + latestTileMetadata.left, y + latestTileMetadata.top, workTile[x + y * tileWidth]);
            }
        }
    }*/


private:
    static constexpr FP StartX = -(FP::fromInt(Width - 1) * kGridCellSize) / FP::fromInt(2);
    static constexpr FP StartY = (FP::fromInt(Height - 1) * kGridCellSize) / FP::fromInt(2);
    static constexpr FP StartZ = ZOffsetFromCamera;
    using GridT = OccupancyGrid<Width, Height, Depth>;

    static u16 getPipeColorFromTileColor(const u8 tileColor) {
        return kPipeColors[tileColor & 0b111];
    }

    [[NO_INLINE_ATTR]]
    static constexpr Vec3 gridToWorld(const FastIVec3& gridPos) {
        return {
            StartX + (FP::fromInt(gridPos.x) * kGridCellSize),
            StartY - (FP::fromInt(gridPos.y) * kGridCellSize),
            StartZ + (FP::fromInt(gridPos.z) * kGridCellSize)
        };
    }


    static NodeType getAdvanceStraightNodeType(const FastIVec3& dir) {
        if (dir.x != 0) {
            return NodeType::LeftToRight;
        }
        if (dir.y != 0) {
            return NodeType::TopToBottom;
        }

        return NodeType::FrontToBack;
    }

    static std::array<FastIVec3, 4> getRandomPermutationPossibleDirections(const FastIVec3& currentDirection) {
        std::array<FastIVec3, 4> result{};
        const u8 perms = DIR_PERMS[Random::index(24)];

        for (i32 i = 0; i < 4; ++i) {
            const u32 dir = (perms >> (i * 2)) & 0b11;
            const i32 sign = static_cast<i32>(dir & 1) * 2 - 1;
            const bool secondAxis = (dir >> 1) != 0;

            if (currentDirection.x != 0) {
                result[i] = secondAxis ? FastIVec3::fromInts(0, 0, sign)
                                       : FastIVec3::fromInts(0, sign, 0);
            } else if (currentDirection.y != 0) {
                result[i] = secondAxis ? FastIVec3::fromInts(0, 0, sign)
                                       : FastIVec3::fromInts(sign, 0, 0);
            } else {
                result[i] = secondAxis ? FastIVec3::fromInts(0, sign, 0)
                                       : FastIVec3::fromInts(sign, 0, 0);
            }
        }

        return result;
    }

    static FastIVec3 getRandomDirection() {
        static constexpr std::array<FastIVec3, 6> kDirections = {{
            { .x = 1,  .y = 0,  .z = 0}, {.x = -1,  .y = 0,  .z = 0},
            { .x = 0,  .y = 1,  .z = 0}, { .x = 0, .y = -1,  .z = 0},
            { .x = 0,  .y = 0,  .z = 1}, { .x = 0,  .y = 0, .z = -1}
        }};
        return kDirections[Random::index(6)];
    }

    static constexpr auto DIR_PERMS = []() {
        //24 permutations of u8's
        //each permutation contains a single u8
        //u8 encodes 4 possible directions the pipe can take, each direction encoded in 2 bits and then an if is taken
        std::array<u8, 24> result{};
        std::array<u8, 4> blocks{0b00, 0b01, 0b10, 0b11};

        i32 i = 0;
        do {
            result[i++] = static_cast<uint8_t>(
                (blocks[0] << 6) |
                (blocks[1] << 4) |
                (blocks[2] << 2) |
                (blocks[3] << 0)
            );
        } while (std::ranges::next_permutation(blocks).found);
        return result;
    }();


    static u16 getRandomPipeColor(u8& outIndex) {
        if (remainingColorIndices == 0) remainingColorIndices = kPipeColors.size();

        const u8 pick = Random::index(remainingColorIndices);
        --remainingColorIndices;
        std::swap(colorIndices[pick], colorIndices[remainingColorIndices]);
        outIndex = colorIndices[remainingColorIndices];
        return kPipeColors[outIndex];
    }

    static u16 getPipeColorFromIndex(const u8 index) {
        return kPipeColors[index];
    }

    [[NO_INLINE_ATTR]]
    static void flush() {
        if constexpr (Checked) {
            assert(flushFunction != nullptr && "Please set flush function");
        }
        if (flushFunction == nullptr) {
            return;
        }
        flushFunction(workTile.data(), latestTileMetadata.left, latestTileMetadata.right, latestTileMetadata.top, latestTileMetadata.bottom, latestTileMetadata.right - latestTileMetadata.left, latestTileMetadata.bottom - latestTileMetadata.top, kTileArea);
    }
private:
    struct GridMetadata {
        u32 area{};
        u8 width{}, height{}, minX{}, minY{};
        std::array<u16, Width * Height * Depth> cellTileMetadata{};
        std::array<u16, Height * Depth> cellTileTopBottomMetadata{};
        FP tracePadding = FP::fromInt(0);
    };
    struct TileMetadata {
        u8 left{}, top{}, right{}, bottom{};
    };

    static constexpr TileMetadata unpackTileMetadata(const u16 metadata) {
        return TileMetadata{.left = metadata & 0xFF,.right = (metadata >> 8) & 0xFF};
    }

    static constexpr void appendMetadataTopBottom(const u32 gridY, const u32 gridZ, TileMetadata& metadata) {
        const u16 data = kCellsTilesTopBottomMetadata[GridT::posToCoordForMetadata(gridY, gridZ)];
        metadata.top = data & 0xFF;
        metadata.bottom = (data >> 8) & 0xFF;
    }

    static constexpr u32 measureCellTile(IVec3 pos) {
        constexpr NodeType types[] = {NodeType::TopToBottom, NodeType::LeftToRight, NodeType::FrontToBack, NodeType::SphereJoint};
        MeasuringRenderer<ViewportWidth, ViewportHeight> mr{};
        for (NodeType type : types) {
            drawNode<decltype(mr), false>(mr, type, pos.toFast(), kMaxAnimationState, FastIVec3::zero(), 0);
        }
        if (mr.minX >= mr.maxX || mr.minY >= mr.maxY) {
            return 0;
        }
        return static_cast<u32>(mr.minX) | (static_cast<u32>(mr.minY) << 8) | (static_cast<u32>(mr.maxX) << 16) |
               (static_cast<u32>(mr.maxY) << 24);
    }

    template <u32 I>
    static constexpr u32 measuredCellTile =
        measureCellTile(IVec3::fromInts(I % Width, (I / Width) % Height, I / (Width * Height)));

    static constexpr GridMetadata calculateGridCellTileArea(CompactProjection<FPSize> proj, const u32* measured = nullptr) {
        GridMetadata out{};
        const FP half = FP::fromFloat(0.5f);
        const FP screenX = FP::fromInt(ViewportWidth) * half;
        const FP screenY = FP::fromInt(ViewportHeight) * half;
        const FP fx = screenX * proj.scaleX, fy = screenY * proj.scaleY;
        const FP gridX = FP::fromInt(Width) * half, gridY = FP::fromInt(Height) * half;
        for (i32 z = 0; z < Depth; ++z) {
            const FP d = StartZ / kGridCellSize + FP::fromInt(z);
            for (i32 y = 0; y < Height; ++y) {
                for (i32 x = 0; x < Width; ++x) {
                    const u32 rect = measured ? measured[(z * Height + y) * Width + x] : measureCellTile(IVec3::fromInts(x, y, z));
                    if (!rect) {
                        continue;
                    }
                    const u8 x0 = static_cast<u8>(rect);
                    const u8 y0 = static_cast<u8>(rect >> 8);
                    const u8 x1 = static_cast<u8>(rect >> 16);
                    const u8 y1 = static_cast<u8>(rect >> 24);
                    out.cellTileMetadata[GridT::posToCoord(x, y, z)] = (x1 << 8) | x0;
                    out.width = std::max(out.width, static_cast<u8>(x1 - x0));
                    out.height = std::max(out.height, static_cast<u8>(y1 - y0));

                    u16 topBottomData = out.cellTileTopBottomMetadata[GridT::posToCoordForMetadata(y, z)];
                    if (topBottomData == 0) {
                        topBottomData |= 0xFF;
                    }
                    u8 topBottomY0 = topBottomData & 0xFF;
                    u8 topBottomY1 = topBottomData >> 8;

                    topBottomY0 = std::min(topBottomY0, y0);
                    topBottomY1 = std::max(topBottomY1, y1);
                    out.cellTileTopBottomMetadata[GridT::posToCoordForMetadata(y, z)] = (topBottomY1 << 8) | topBottomY0;
                    if (d <= FP::fromInt(0)) {
                        continue;
                    }
                    const FP left = gridX + ((FP::fromInt(x0) - screenX) / fx) * d;
                    const FP right = gridX + ((FP::fromInt(x1) - screenX) / fx) * d;
                    const FP top = gridY + ((FP::fromInt(y0) - screenY) / fy) * d;
                    const FP bottom = gridY + ((FP::fromInt(y1) - screenY) / fy) * d;
                    out.tracePadding = std::max(
                        {out.tracePadding,
                         FP::fromInt(x) - left,
                         right - FP::fromInt(x + 1),
                         FP::fromInt(y) - top,
                         bottom - FP::fromInt(y + 1)}
                    );
                }
            }
        }
        out.area = static_cast<u32>(out.width) * out.height;
        return out;
    }

    using GridCellVisitedCallback = void (*)(RenderData* ctx, const FastIVec3& pos, bool isFg);

    struct TraceCubesData {
        FP firstNear;
        FP x0, x1, y0, y1;
        FP dxLeft, dxRight, dyTop, dyBot;
        TileMetadata targetTile;
    };
    [[NO_INLINE_ATTR]]
    static TraceCubesData prepareTraceCubesData(const Vec3& cameraPosWorld, const FastIVec3& targetGridPos)
    {
        const auto [tx, ty, tz] = targetGridPos;
        if (tx < 0 || tx >= Width || ty < 0 || ty >= Height || tz < 0 || tz >= Depth) {
            return {};
        }
        auto targetTile = unpackTileMetadata(kCellsTilesMetadata[GridT::posToCoord(tx, ty, tz)]);
        appendMetadataTopBottom(targetGridPos.y, targetGridPos.z, targetTile);
        const auto [targetLeft, targetTop, targetRight, targetBottom] = targetTile;

        const FP half = FP::fromFloat(0.5f);
        const FP screenX = FP::fromInt(ViewportWidth) * half;
        const FP screenY = FP::fromInt(ViewportHeight) * half;
        const FP fx = screenX * Projection.scaleX;
        const FP fy = screenY * Projection.scaleY;
        const FP dxLeft = (FP::fromInt(targetLeft) - screenX) / fx;
        const FP dxRight = (FP::fromInt(targetRight) - screenX) / fx;
        const FP dyTop = (FP::fromInt(targetTop) - screenY) / fy;
        const FP dyBot = (FP::fromInt(targetBottom) - screenY) / fy;

        const FP gridX = FP::fromInt(Width) * half, gridY = FP::fromInt(Height) * half;
        const FP firstNear = StartZ / kGridCellSize - half;
        const FP nearZ = firstNear + FP::fromInt(Depth - 1), farZ = nearZ + FP::fromInt(1);
        const FP pad = kGridMetadata.tracePadding;
        const FP x0 = gridX + std::min(dxLeft * nearZ, dxLeft * farZ) - pad;
        const FP x1 = gridX + std::max(dxRight * nearZ, dxRight * farZ) + pad;
        const FP y0 = gridY + std::min(dyTop * nearZ, dyTop * farZ) - pad;
        const FP y1 = gridY + std::max(dyBot * nearZ, dyBot * farZ) + pad;
        return {firstNear, x0, x1, y0, y1, dxLeft, dxRight, dyTop, dyBot, targetTile};
    }
    template <GridCellVisitedCallback VisitCallback>
    static void traceCubes(const Vec3& cameraPosWorld, const FastIVec3& targetGridPos, RenderData* ctx) {
        const bool cameraAtOrigin = cameraPosWorld.x.raw() == 0 && cameraPosWorld.y.raw() == 0 && cameraPosWorld.z.raw() == 0;
        if (!cameraAtOrigin) {
            return;
        }
        auto traceData = prepareTraceCubesData(cameraPosWorld, targetGridPos);

        bool isFg = false;
        for (i32 z = static_cast<i32>(Depth) - 1; z >= 0; --z) {
            const bool inFrontOfEye = traceData.firstNear + FP::fromInt(z) > FP::fromInt(0);
            const i32 xMin = inFrontOfEye ? std::max<i32>(0, static_cast<i32>(traceData.x0.ceil()) - 1) : 0;
            const i32 xMax =
                inFrontOfEye ? std::min(static_cast<i32>(Width) - 1, static_cast<i32>(traceData.x1.floor())) : static_cast<i32>(Width) - 1;
            i32 yMin = inFrontOfEye ? std::max<i32>(0, static_cast<i32>(traceData.y0.ceil()) - 1) : 0;
            i32 yMax = inFrontOfEye ? std::min(static_cast<i32>(Height) - 1, static_cast<i32>(traceData.y1.floor())) : static_cast<i32>(Height) - 1;

            // On each axis, take whichever endpoint is farther from the centered camera.
            while (yMin <= yMax) {
                const i32 y = yMin + yMax + 1 < Height ? yMin++ : yMax--;
                i32 lo = xMin, hi = xMax;
                while (lo <= hi) {
                    const i32 x = lo + hi + 1 < Width ? lo++ : hi--;
                    if (x == targetGridPos.x && y == targetGridPos.y && z == targetGridPos.z) {
                        isFg = true;
                        continue;
                    }
                    TileMetadata candidateTile = unpackTileMetadata(kCellsTilesMetadata[GridT::posToCoord(x, y, z)]);
                    appendMetadataTopBottom(y, z, candidateTile);
                    if (candidateTile.left >= traceData.targetTile.right || candidateTile.right <= traceData.targetTile.left ||
                        candidateTile.top >= traceData.targetTile.bottom || candidateTile.bottom <= traceData.targetTile.top) {
                        continue;
                    }

                    const FastIVec3 pos = FastIVec3::fromInts(x, y, z);
                    VisitCallback(ctx, pos, isFg);
                }
            }
            traceData.x0 -= traceData.dxLeft;
            traceData.x1 -= traceData.dxRight;
            traceData.y0 -= traceData.dyTop;
            traceData.y1 -= traceData.dyBot;
        }
    }
    static inline std::array<PipeInfo, PipesCount> pipes{};
    static inline GridT grid;
    static inline ColorGrid<Width, Height, Depth> colorGrid;

public:
    static const GridMetadata kGridMetadata;
    static constexpr const auto& kCellsTilesMetadata = kGridMetadata.cellTileMetadata;
    static constexpr const auto& kCellsTilesTopBottomMetadata = kGridMetadata.cellTileTopBottomMetadata;
    static u16 getPixelColorFromTileColor(const u8 tileColor) {
        const u16 pipeColor = getPipeColorFromTileColor(tileColor);
        return Renderer::shadeRGB565(pipeColor, (tileColor >> 3) * 8);
    }
private:

    template <bool ResetTile = true>
    [[NO_INLINE_ATTR]]
    static TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver> createTileRenderer(const u32 x, u32 y, u32 z) {
        const u32 cellTileInfo = kGridMetadata.cellTileMetadata[GridT::posToCoord(x, y, z)];
        TileMetadata metadata = unpackTileMetadata(cellTileInfo);
        appendMetadataTopBottom(y, z, metadata);
        latestTileMetadata = metadata;
        if constexpr (ResetTile) {
            workTile.fill(0);
            workTileFgBgHelper.fill(0);
        }
        return TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>(workTile, workTileFgBgHelper, metadata.left, metadata.top, metadata.right, metadata.bottom);
    }

    template <bool ResetTile = true>
    static TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver> createTileRenderer(const FastIVec3& gridPos) {
        return createTileRenderer<ResetTile>(gridPos.x, gridPos.y, gridPos.z);
    }
    friend class TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>;
    static inline TileMetadata latestTileMetadata{};
    static inline std::array<u8, kTileArea> workTile{};
    static inline std::array<u8, kTileArea / 8 + 1> workTileFgBgHelper{};
    static inline FlushFunc flushFunction = nullptr;
};
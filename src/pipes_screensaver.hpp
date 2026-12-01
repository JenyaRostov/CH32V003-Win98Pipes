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
    IVec3<i8> pos;
    IVec3<i8> dir;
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
private:
    using FP = FixedPoint<FPSize>;
    using Vec3 = Vec3<FPSize>;
    using Vec2 = Vec2<FPSize>;
    using IVec3 = IVec3<i8>;
    static constexpr double kChanceToRotate = 0.1;
    static constexpr FP kGridCellSize = FP::fromInt(4); // in all dimensions
    constexpr static std::array<u32, 4> kPipeColors = {
        0xFF333300, // Bright Red
        0x33FF3300, // Neon Green
        0x11FFFF00, // Bright Cyan
        0xFF33BB00,  // Hot Magenta / Pink
        /*0xFF991100, // Vivid Orange
        0xFFEE1100, // Bright Yellow
        0x3377FF00, // Electric Blue
        0xBB33FF00, // Vivid Purple*/
    };
    static_assert(kPipeColors.size() <= 4, "Only 4 pipe colors are supported");
    constexpr static u8 kMaxAnimationState = 3;
public:
    using FlushFunc = void (*)();
    static void setFlushFunction(const FlushFunc flushFunc) {
        flushFunction = flushFunc;
    }
    // Starts a pipe at the given coordinates and immediately renders it
    static void setPipeCoords(const u32 pipeIndex, const u8 x, const u8 y, const u8 z) {
        assert(pipeIndex < PipesCount);
        u8 colorIndex;
        const u16 color = getRandomPipeColor(colorIndex);
        grid.setNodeType(x, y, z, NodeType::SphereJoint);
        colorGrid.setNodeColorIndex(x, y, z, colorIndex);

        pipes[pipeIndex].state = PipeState::Starting;
        pipes[pipeIndex].pos = {x, y, z};
        pipes[pipeIndex].color = color;
        pipes[pipeIndex].colorIndex = colorIndex;
        IVec3 dir = getRandomDirection();
        if (x == 0 && dir.x == -1) {
            dir.x = 1;
        }
        if (x == Width - 1 && dir.x == 1) {
            dir.x = -1;
        }
        if (y == 0 && dir.y == -1) {
            dir.y = 1;
        }
        if (y == Height - 1 && dir.y == 1) {
            dir.y = -1;
        }
        if (z == 0 && dir.z == -1) {
            dir.z = 1;
        }
        if (z == Depth - 1 && dir.z == 1) {
            dir.z = -1;
        }
        pipes[pipeIndex].dir = dir;
        auto renderer = createTileRendererAndResetTile(IVec3::fromInts(x, y, z));
        renderNodeFgBg(IVec3::fromInts(x, y, z));
        renderer.setMode(TileRendererMode::FillingWork);
        drawNode<decltype(renderer), true>(renderer, NodeType::SphereJoint, IVec3::fromInts(x, y, z), kMaxAnimationState, IVec3::zero(), color);
        flush();
    }

    static void step() {
        const auto advancePipe = [&](PipeInfo& info) {
            info.stepsSinceRotation++;
            info.pos += info.dir;
            const NodeType type = getAdvanceStraightNodeType(info.dir);
            grid.setNodeType(info.pos.x, info.pos.y, info.pos.z, type);
            //renderCell(info, type, info.pos);
            info.state = PipeState::Extruding;
            info.currentExtrusionState = 0;
        };
        const auto checkPipeAdvanceHitSomething = [&](const IVec3& curPos, const IVec3& dir) {
            const auto [x, y, z] = curPos + dir;
            if (x < Width && x >= 0 && y < Height && y >= 0 && z < Depth && z >= 0 && grid.isNodeEmpty(x, y, z))
                return false;
            return true;
        };
        //TODO: sort the pipes by dist
        for (PipeInfo& pipe : pipes) {
            switch (pipe.state) {
            case PipeState::None: {
                break;
            }
            case PipeState::Starting: {
                pipe.state = PipeState::Moving;
                advancePipe(pipe);
                break;
            }
            case PipeState::Extruding: {
                auto a = 1;
                const NodeType type = getAdvanceStraightNodeType(pipe.dir);
                renderCell(pipe, type, pipe.pos);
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
                const IVec3& pos = pipe.pos;
                const auto [x, y, z] = pos + pipe.dir;
                const bool canContinueStraight =
                    x < Width && x >= 0 && y < Height && y >= 0 && z < Depth && z >= 0 && grid.isNodeEmpty(x, y, z);
                const bool willHitWallAfterNextStep = checkPipeAdvanceHitSomething(pos + pipe.dir, pipe.dir);

                //enforce at least 1 straight segment before rotations
                if ((willHitWallAfterNextStep || Random::chance<kChanceToRotate>()) && pipe.stepsSinceRotation > 0) {
                    const auto newDirections = getRandomPermutationPossibleDirections(pipe.dir);
                    const IVec3 nextPos = pos + pipe.dir;
                    bool foundNewDir = false;
                    for (const auto& newDir : newDirections) {
                        const IVec3 newPos = nextPos + newDir;
                        if (newPos.x < 0 || newPos.y < 0 || newPos.z < 0 || newPos.x >= Width || newPos.y >= Height || newPos.z >= Depth) {
                            continue;
                        }

                        if (grid.isNodeEmpty(newPos)) {
                            //Check if turning to that direction would create a double rotation (two rotations in a row)
                            if (checkPipeAdvanceHitSomething(newPos, newDir)) {
                                continue;
                            }
                            pipe.dir = newDir;
                            pipe.pos = nextPos;
                            foundNewDir = true;
                            grid.setNodeType(nextPos, NodeType::SphereJoint);
                            renderCell(pipe, NodeType::SphereJoint, pipe.pos);
                            pipe.stepsSinceRotation = 0;
                            advancePipe(pipe);
                            break;
                        }
                    }
                    if (!foundNewDir) {
                        pipe.state = PipeState::None;
                        break;
                    }
                } else {
                    advancePipe(pipe);
                }
            }
            default:
                break;
            }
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
    drawNode(RenderT& renderer, const NodeType type, const IVec3& pos, const u8 straightSegmentAnimationState, const IVec3& segmentDirection, const u16 color565) {
        constexpr FP straightSegmentRadius = FP::fromFloat(0.5);
        //pipe going left to right, applies to end pos


        const auto worldPos = gridToWorld(pos);
        Vec3 start = worldPos;
        Vec3 end = worldPos;

        switch (type) {
        case NodeType::SphereJoint: {
            Renderer::renderImposterSphere<RenderT, FPSize, ViewportWidth, ViewportHeight, Shaded>(
                renderer,
                worldPos,
                FP::fromInt(2),
                Projection,
                color565,
                Vec3::fromInts(0, 0, 0)
            );
            break;
        }
        case NodeType::LeftToRight: {
            //left to right
            if (segmentDirection.x > 0) {
                end += kLeftToRightOffsetFrames[straightSegmentAnimationState];
                start -= Vec3::fromFloats(2.1, 0, 0);
            } else {
                end += Vec3::fromInts(2, 0, 0);
                start -= kLeftToRightOffsetFrames[straightSegmentAnimationState];
            }
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                Vec3::fromInts(0, 0, 0),
                FP::fromFloat(1.5),
                color565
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
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                Vec3::fromInts(0, 0, 0),
                FP::fromInt(0),
                color565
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
            Renderer::render3DCylinder<RenderT, FPSize, ViewportWidth, ViewportHeight, Projection, Shaded>(
                renderer,
                start,
                end,
                straightSegmentRadius,
                Vec3::fromInts(0, 0, 0),
                FP::fromInt(0),
                color565
            );
            break;
        }
        default:
            break;
        }
    }


    [[NO_INLINE_ATTR]]
    static void gridRenderer(void* ctx, const IVec3& pos, const bool isFg) {
        using RenderT = TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>;
        struct RenderData {
            RenderT renderer;
            IVec3 pos;
            u16 color;
        };
        auto data = static_cast<RenderData*>(ctx);
        const NodeType nodeType = grid.getNodeType(pos.x, pos.y, pos.z);
        if (nodeType == NodeType::None) {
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
        drawNode<decltype(data->renderer), true>(data->renderer, nodeType, pos, animationState,  segmentDir, getPipeColorFromIndex(colorGrid.getNodeColorIndex(pos)));

    };
    //TODO: In Renderer check if pixel is writable - if not DO NOT compute Shading
    static void renderNodeFgBg(const IVec3& pos) {
        using RenderT = TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>;
        struct RenderData {
            RenderT renderer;
            IVec3 pos;
            u16 color;
        };
        RenderData data{.renderer = createTileRendererAndResetTile(pos), .pos = pos};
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

    static void renderCell(const PipeInfo& pipe, const NodeType type, const IVec3& pos) {
        auto renderer = createTileRendererAndResetTile(pos);
        renderNodeFgBg(pos);
        renderer.setMode(TileRendererMode::FillingWork);
        drawNode<decltype(renderer), true>(renderer, type, pos, pipe.currentExtrusionState, pipe.dir, pipe.color);
        colorGrid.setNodeColorIndex(pos, pipe.colorIndex);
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

    //just does some tests
    template <typename RenderT>
    static void drawTest(RenderT& renderer) {
        const auto drawStuff = [&](IVec3 pos, u8 colorIndex, NodeType nodeType) {
            PipeInfo dummyPipe{.state = PipeState::Moving, .pos = pos, .dir = IVec3::fromInts(0,0,0), .color = Renderer::packRgb565(kPipeColors[colorIndex]), .colorIndex = (u8)(0)};
            grid.setNodeType(pos, nodeType);
            renderCell(dummyPipe, nodeType, pos);
        };

        int z = 0;
        //int x = 9;
        for (int i = 0; i < 10; i++) {
            drawStuff(IVec3::fromInts(0,i, z), 0, NodeType::SphereJoint);
            for (int j = 1; j < 10; j++) {
                drawStuff(IVec3::fromInts(j,i, z), 0, NodeType::LeftToRight);
            }
            drawStuff(IVec3::fromInts(9,i, z), 0, NodeType::SphereJoint);
        }
    }


private:
    static constexpr FP StartX = -(FP::fromInt(Width - 1) * kGridCellSize) / FP::fromInt(2);
    static constexpr FP StartY = (FP::fromInt(Height - 1) * kGridCellSize) / FP::fromInt(2);
    static constexpr FP StartZ = ZOffsetFromCamera;
    using GridT = OccupancyGrid<Width, Height, Depth>;
    static constexpr Vec3 gridToWorld(const IVec3 gridPos) {
        return {
            StartX + (FP::fromInt(gridPos.x) * kGridCellSize),
            StartY - (FP::fromInt(gridPos.y) * kGridCellSize),
            StartZ + (FP::fromInt(gridPos.z) * kGridCellSize)
        };
    }

    static NodeType getAdvanceStraightNodeType(const IVec3& dir) {
        if (dir.x != 0) {
            return NodeType::LeftToRight;
        }
        if (dir.y != 0) {
            return NodeType::TopToBottom;
        }

        return NodeType::FrontToBack;
    }

    static const std::array<IVec3, 4>& getRandomPermutationPossibleDirections(const IVec3 currentDirection) {
        if (currentDirection.x != 0) {
            return X_PERMS[Random::index(24)];
        } else if (currentDirection.y != 0) {
            return Y_PERMS[Random::index(24)];
        } else {
            return Z_PERMS[Random::index(24)];
        }
    }

    static const std::array<IVec3, 4>& getPossiblePipeDirections(const IVec3 currentDirection) {
        if (currentDirection.x != 0) {
            return X_PERP;
        } else if (currentDirection.y != 0) {
            return Y_PERP;
        } else {
            return Z_PERP;
        }
    }

    static IVec3 getRandomDirection() {
        switch (Random::index(3)) {
        case 0:
            return X_PERMS[Random::index(24)][Random::index(4)];
        case 1:
            return Y_PERMS[Random::index(24)][Random::index(4)];
        default:
            return Z_PERMS[Random::index(24)][Random::index(4)];
        }
    }

    static constexpr std::array X_PERP =
        {IVec3::fromInts(0, 1, 0), IVec3::fromInts(0, -1, 0), IVec3::fromInts(0, 0, 1), IVec3::fromInts(0, 0, -1)};

    static constexpr std::array Y_PERP =
        {IVec3::fromInts(1, 0, 0), IVec3::fromInts(-1, 0, 0), IVec3::fromInts(0, 0, 1), IVec3::fromInts(0, 0, -1)};
    static constexpr std::array Z_PERP =
        {IVec3::fromInts(1, 0, 0), IVec3::fromInts(-1, 0, 0), IVec3::fromInts(0, 1, 0), IVec3::fromInts(0, -1, 0)};

    static constexpr auto permuteArray(const std::array<IVec3, 4> in) {
        std::array<std::array<IVec3, 4>, 24> result{};
        std::array<int, 4> idx = {0, 1, 2, 3};
        int count = 0;

        do {
            result[count++] = {in[idx[0]], in[idx[1]], in[idx[2]], in[idx[3]]};
        } while (std::ranges::next_permutation(idx).found);

        return result;
    };

    static constexpr auto X_PERMS = permuteArray(X_PERP);
    static constexpr auto Y_PERMS = permuteArray(Y_PERP);
    static constexpr auto Z_PERMS = permuteArray(Z_PERP);

    static u16 getRandomPipeColor(u8& outIndex) {
        outIndex = Random::index(kPipeColors.size());
        return Renderer::packRgb565(kPipeColors[outIndex]);
    }

    static u16 getPipeColorFromIndex(const u8 index) {
        return Renderer::packRgb565(kPipeColors[index]);
    }

    static void flush() {
        if constexpr (Checked) {
            assert(flushFunction != nullptr && "Please set flush function");
        }
        if (flushFunction == nullptr) {
            return;
        }
        flushFunction();
    }
private:
    struct GridMetadata {
        u32 area{};
        u8 width{}, height{}, minX{}, minY{};
        std::array<u32, Width * Height * Depth> cellTileMetadata{};
        FP tracePadding = FP::fromInt(0);
    };
    struct TileMetadata {
        u8 left{}, top{}, right{}, bottom{};
    };

    static constexpr TileMetadata unpackTileMetadata(const u32 metadata) {
        return TileMetadata{.left = metadata & 0xFF, .top = (metadata >> 8) & 0xFF, .right = (metadata >> 16) & 0xFF, .bottom = (metadata >> 24) & 0xFF};
    }
    static constexpr u32 measureCellTile(IVec3 pos) {
        constexpr NodeType types[] = {NodeType::TopToBottom, NodeType::LeftToRight, NodeType::FrontToBack, NodeType::SphereJoint};
        MeasuringRenderer<ViewportWidth, ViewportHeight> mr{};
        for (NodeType type : types) {
            drawNode<decltype(mr), false>(mr, type, pos, kMaxAnimationState, IVec3::zero(), 0);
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
                    out.cellTileMetadata[GridT::posToCoord(x, y, z)] = rect;
                    const u8 x0 = static_cast<u8>(rect), y0 = static_cast<u8>(rect >> 8);
                    const u8 x1 = static_cast<u8>(rect >> 16), y1 = static_cast<u8>(rect >> 24);
                    out.width = std::max(out.width, static_cast<u8>(x1 - x0));
                    out.height = std::max(out.height, static_cast<u8>(y1 - y0));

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

    using GridCellVisitedCallback = void (*)(void* ctx, const IVec3& pos, bool isFg);

    template <GridCellVisitedCallback VisitCallback>
    static void traceCubes(const Vec3& cameraPosWorld, const IVec3& targetGridPos, void* ctx) {
        const bool cameraAtOrigin = cameraPosWorld.x.raw() == 0 && cameraPosWorld.y.raw() == 0 && cameraPosWorld.z.raw() == 0;
        assert(cameraAtOrigin);
        if (!cameraAtOrigin) {
            return;
        }

        const auto [tx, ty, tz] = targetGridPos;
        if (tx < 0 || tx >= Width || ty < 0 || ty >= Height || tz < 0 || tz >= Depth) {
            return;
        }
        const u32 tile = kCellsTilesMetadata[GridT::posToCoord(tx, ty, tz)];
        if (tile == 0) {
            return;
        }
        const u8 left = static_cast<u8>(tile), top = static_cast<u8>(tile >> 8);
        const u8 right = static_cast<u8>(tile >> 16), bottom = static_cast<u8>(tile >> 24);

        const FP half = FP::fromFloat(0.5f);
        const FP screenX = FP::fromInt(ViewportWidth) * half;
        const FP screenY = FP::fromInt(ViewportHeight) * half;
        const FP fx = screenX * Projection.scaleX;
        const FP fy = screenY * Projection.scaleY;
        const FP dxLeft = (FP::fromInt(left) - screenX) / fx;
        const FP dxRight = (FP::fromInt(right) - screenX) / fx;
        const FP dyTop = (FP::fromInt(top) - screenY) / fy;
        const FP dyBot = (FP::fromInt(bottom) - screenY) / fy;

        const FP gridX = FP::fromInt(Width) * half, gridY = FP::fromInt(Height) * half;
        const FP firstNear = StartZ / kGridCellSize - half;
        const FP nearZ = firstNear + FP::fromInt(Depth - 1), farZ = nearZ + FP::fromInt(1);
        const FP pad = kGridMetadata.tracePadding;
        FP x0 = gridX + std::min(dxLeft * nearZ, dxLeft * farZ) - pad;
        FP x1 = gridX + std::max(dxRight * nearZ, dxRight * farZ) + pad;
        FP y0 = gridY + std::min(dyTop * nearZ, dyTop * farZ) - pad;
        FP y1 = gridY + std::max(dyBot * nearZ, dyBot * farZ) + pad;

        bool isFg = false;
        for (i32 z = static_cast<i32>(Depth) - 1; z >= 0; --z) {
            const bool inFrontOfEye = firstNear + FP::fromInt(z) > FP::fromInt(0);
            const i32 xMin = inFrontOfEye ? std::max<i32>(0, static_cast<i32>(x0.ceil()) - 1) : 0;
            const i32 xMax =
                inFrontOfEye ? std::min(static_cast<i32>(Width) - 1, static_cast<i32>(x1.floor())) : static_cast<i32>(Width) - 1;
            i32 yMin = inFrontOfEye ? std::max<i32>(0, static_cast<i32>(y0.ceil()) - 1) : 0;
            i32 yMax = inFrontOfEye ? std::min(static_cast<i32>(Height) - 1, static_cast<i32>(y1.floor())) : static_cast<i32>(Height) - 1;

            // On each axis, take whichever endpoint is farther from the centered camera.
            while (yMin <= yMax) {
                const i32 y = yMin + yMax + 1 < Height ? yMin++ : yMax--;
                i32 lo = xMin, hi = xMax;
                while (lo <= hi) {
                    const i32 x = lo + hi + 1 < Width ? lo++ : hi--;
                    if (x == tx && y == ty && z == tz) {
                        isFg = true;
                        continue;
                    }
                    const u32 rect = kCellsTilesMetadata[GridT::posToCoord(x, y, z)];
                    if (rect == 0 || static_cast<u8>(rect) >= right || static_cast<u8>(rect >> 16) <= left ||
                        static_cast<u8>(rect >> 8) >= bottom || static_cast<u8>(rect >> 24) <= top) {
                        continue;
                    }

                    const IVec3 pos = IVec3::fromInts(x, y, z);
                    VisitCallback(ctx, pos, isFg);
                }
            }
            x0 -= dxLeft;
            x1 -= dxRight;
            y0 -= dyTop;
            y1 -= dyBot;
        }
    }
    static inline std::array<PipeInfo, PipesCount> pipes{};
    static inline GridT grid;
    static inline ColorGrid<Width, Height, Depth> colorGrid;

    static const GridMetadata kGridMetadata;
    static constexpr const auto& kCellsTilesMetadata = kGridMetadata.cellTileMetadata;
    constexpr static u32 kTileArea =
#include "pipe_metadata_gen/tile_area_size.inc"



        [[NO_INLINE_ATTR]]
    static TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver> createTileRendererAndResetTile(const IVec3 gridPos) {
        const u32 cellTileInfo = kGridMetadata.cellTileMetadata[GridT::posToCoord(gridPos.x, gridPos.y, gridPos.z)];
        const TileMetadata metadata = unpackTileMetadata(cellTileInfo);
        latestTileMetadata = metadata;
        workTile.fill(0);
        workTileFgBgHelper.fill(0);
        return TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>(workTile, workTileFgBgHelper, metadata.left, metadata.top, metadata.right, metadata.bottom);
        //return TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>(metadata.left, metadata.top, metadata.right, metadata.bottom);
    }
    friend class TileRenderer<ViewportWidth, ViewportHeight, kTileArea, PipesScreensaver>;
    static inline TileMetadata latestTileMetadata{};
    static inline std::array<u16, kTileArea> workTile{};
    static inline std::array<u8, kTileArea / 8 + 1> workTileFgBgHelper{};
    static inline FlushFunc flushFunction = nullptr;
};
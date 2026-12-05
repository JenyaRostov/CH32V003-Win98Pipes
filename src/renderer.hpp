#pragma once
#include "assert_configs.hpp"
#include "compact_projection.hpp"
#include "fixed_point.hpp"
#include "utils.hpp"
#include "vec.hpp"
namespace Renderer {
static constexpr u16 packRgb565(const u8 r, const u8 g, const u8 b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }

static constexpr u16 packRgb565(const u32 color) {
    const u8 r = (color >> 24) & 0xFF;
    const u8 g = (color >> 16) & 0xFF;
    const u8 b = (color >> 8) & 0xFF;
    return packRgb565(r, g, b);
}
template <typename RenderT, i32 ViewportWidth, i32 ViewportHeight>
static constexpr void drawHorizontalLine(RenderT& renderer, const i32 y, i32 xStart, i32 xEnd, const u8 color) {
    if (xEnd < xStart) {
        std::swap(xStart, xEnd);
    }
    const i32 height = ViewportHeight;
    if (y < 0 || y >= height) {
        return;
    }
    xStart = std::max<i32>(xStart, 0);
    xEnd = std::min(xEnd, static_cast<i32>(ViewportWidth) - 1);
    if (xStart > xEnd) {
        return;
    }

    renderer.fill(xStart, y, xEnd - xStart + 1, color);
}

[[NO_INLINE_ATTR]]
static constexpr u16 shadeRGB565(const u16 color, const i32 scale256) {
    const u32 r = (((color >> 11) & 0x1F) * scale256) >> 8;
    const u32 g = (((color >> 5) & 0x3F) * scale256) >> 8;
    const u32 b = ((color & 0x1F) * scale256) >> 8;

    return static_cast<u16>((r << 11) | (g << 5) | b);
}

template <u8 FPSize>
constexpr FixedPoint<FPSize> half = FixedPoint<FPSize>::fromFloat(0.5f);
template <u8 FPSize>
constexpr FixedPoint<FPSize> zero = FixedPoint<FPSize>::fromInt(0);
template <u8 FPSize>
constexpr FixedPoint<FPSize> one = FixedPoint<FPSize>::fromInt(1);

template <typename RenderT, u8 FPSize, i32 ViewportWidth, i32 ViewportHeight, bool Shaded>
[[NO_INLINE_ATTR]]
static constexpr void renderTriangle(
    RenderT& renderer,
    const Vec3<FPSize>& v1In,
    const Vec3<FPSize>& v2In,
    const Vec3<FPSize>& v3In,
    const u8 color,
    FixedPoint<FPSize> k1 = FixedPoint<FPSize>::fromInt(0),
    FixedPoint<FPSize> k2 = FixedPoint<FPSize>::fromInt(0)
) {
    using FP = FixedPoint<FPSize>;
    using Vec3 = Vec3<FPSize>;

    const Vec3* p1 = &v1In;
    const Vec3* p2 = &v2In;
    const Vec3* p3 = &v3In;
    if (p1->y > p2->y)
        std::swap(p1, p2);
    if (p2->y > p3->y)
        std::swap(p2, p3);
    if (p1->y > p2->y)
        std::swap(p1, p2);
    Vec3 v1 = *p1;
    Vec3 v2 = *p2;
    Vec3 v3 = *p3;

    struct IntermediateResult {
        FP longSlope;
        FP du;
        FP k1;
        FP k2;
        u8 color;
    };

    const auto calculateIntermediate = [](IntermediateResult& dst, const Vec3& v1, const Vec3& v2, const Vec3& v3)
                                           __attribute__((noinline)) {
                                               const FP dx12 = v2.x - v1.x;
                                               const FP dy12 = v2.y - v1.y;
                                               const FP dx13 = v3.x - v1.x;
                                               const FP dy13 = v3.y - v1.y;
                                               const FP area2 = dx12 * dy13 - dx13 * dy12;
                                               if (area2 == zero<FPSize>) {
                                                   return false;
                                               }
                                               dst.longSlope = dx13 / dy13;
                                               dst.du = ((v2.z - v1.z) * dy13 - (v3.z - v1.z) * dy12) / area2;
                                               return true;
                                           };
    IntermediateResult dst;
    dst.k1 = k1;
    dst.k2 = k2;
    dst.color = color;
    if (!calculateIntermediate(dst, v1, v2, v3)) {
        return;
    }

    const auto drawHalf = [](const Vec3& top, const Vec3& bottom, const Vec3& v1, IntermediateResult& rst, RenderT& renderer) {
        constexpr FP ambient = half<FPSize>;
        constexpr FP diffuse = FP::fromFloat(0.75f);
        constexpr FP scale = FP::fromInt(31);
        const auto pixelBoundary = [](FP edge) { return static_cast<i32>((edge - half<FPSize>).ceil()); };
        const i32 yBegin = std::max<i32>(0, pixelBoundary(top.y));
        const i32 yEnd = std::min(static_cast<i32>(ViewportHeight), pixelBoundary(bottom.y));
        if (yBegin >= yEnd) {
            return;
        }

        const FP sampleY = FP::fromInt(yBegin) + half<FPSize>;
        const FP dy = bottom.y - top.y;
        const FP shortSlope = (bottom.x - top.x) / dy;

        FP xShort = top.x + shortSlope * (sampleY - top.y);
        FP xLong = v1.x + rst.longSlope * (sampleY - v1.y);

        FP uShort = zero<FPSize>;
        FP uSlope = zero<FPSize>;
        if constexpr (Shaded) {
            uSlope = (bottom.z - top.z) / dy;
            uShort = top.z + uSlope * (sampleY - top.y);
        }

        for (i32 y = yBegin; y < yEnd; ++y) {
            const i32 xBegin = std::max<i32>(0, pixelBoundary(std::min(xShort, xLong)));
            const i32 xEnd = std::min(static_cast<i32>(ViewportWidth), pixelBoundary(std::max(xShort, xLong)));

            if (xBegin < xEnd) {
                if constexpr (Shaded) {
                    FP u = uShort + rst.du * (FP::fromInt(xBegin) + half<FPSize> - xShort);
                    for (i32 x = xBegin; x < xEnd; ++x) {
                        const FP clampedU = std::clamp(u, -one<FPSize>, one<FPSize>);
                        const FP w = (one<FPSize> - clampedU * clampedU).sqrt();
                        const FP ndotl = std::max(zero<FPSize>, clampedU * rst.k1 + w * rst.k2);
                        const i32 intensity = std::min<i32>(31, static_cast<i32>((ambient + diffuse * ndotl) * scale));

                        renderer.setPixel(x, y, (intensity << 3) | (rst.color & 0b111));
                        u += rst.du;
                    }
                } else {
                    drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, y, xBegin, xEnd - 1, rst.color);
                }
            }

            xShort += shortSlope;
            xLong += rst.longSlope;
            if constexpr (Shaded) {
                uShort += uSlope;
            }
        }
    };

    drawHalf(v1, v2, v1, dst, renderer);
    drawHalf(v2, v3, v1, dst, renderer);
}

template <typename RenderT, u8 FPSize, i32 ViewportWidth, i32 ViewportHeight>
static constexpr void renderQuad(
    RenderT& renderer,
    const Vec3<FPSize> v1,
    const Vec3<FPSize>& v2,
    const Vec3<FPSize>& v3,
    const Vec3<FPSize>& v4,
    const u8 color
) {
    renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, false>(renderer, v1, v2, v3, color);
    renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, false>(renderer, v1, v3, v4, color);
}

template <typename RenderT, u8 FPSize, i32 ViewportWidth, i32 ViewportHeight>
static constexpr void renderQuadShaded(
    RenderT& renderer,
    const Vec3<FPSize>& v1, // z encodes the shading information
    const Vec3<FPSize>& v2,
    const Vec3<FPSize>& v3,
    const Vec3<FPSize>& v4,
    const FixedPoint<FPSize> k1,
    const FixedPoint<FPSize> k2,
    const u8 color
) {
    renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, true>(renderer, v1, v2, v3, color, k1, k2);
    renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, true>(renderer, v1, v3, v4, color, k1, k2);
}

template <typename RenderT, u8 FPSize, i32 ViewportWidth, i32 ViewportHeight>

static constexpr void fillRotatedOval(
    RenderT& renderer,
    const i32 cx,
    const i32 cy,
    const FixedPoint<FPSize> rx,
    const FixedPoint<FPSize> ry,
    const FixedPoint<FPSize> cosVal,
    const FixedPoint<FPSize> sinVal,
    const u8 color
) {
    static_assert(FPSize >= 8 && FPSize <= 15, "sin/cos products below assume Q8..Q15");
    if constexpr (AssertConfigs::kFillRotatedOvalAssert) {
        assert(rx < 70 && ry < 70 && rx >= 0 && ry >= 0);
    }
    if (rx <= 0 || ry <= 0 || rx > 16000 || ry > 16000) {
        return;
    }
    using FP = FixedPoint<FPSize>;

    constexpr u32 fracBits = 2;
    constexpr u32 dropBits = FPSize - fracBits;
    const FP rxSqr = (rx * rx);
    const FP rySqr = (ry * ry);
    const FP cosSquared = cosVal * cosVal;
    const FP sinSquared = sinVal * sinVal;
    const FP t1 = rxSqr * sinSquared;
    const FP t2 = rySqr * cosSquared;
    const i32 yMax1 = fastISqrt(static_cast<i32>(t1 + t2 + FP::fromFloat(0.5f)));
    const i32 yMin1 = -yMax1;

    const i32 A = (rySqr * cosSquared + rxSqr * sinSquared).raw() >> dropBits;
    const i32 B = (FP::fromInt(2) * (rySqr - rxSqr) * cosVal * sinVal).raw() >> dropBits;
    const i32 C = (rySqr * sinSquared + rxSqr * cosSquared).raw() >> dropBits;
    const u32 F = static_cast<i32>((rxSqr * rySqr)) << fracBits;

    const i32 twoA = 2 * A;
    const i32 twoC = 2 * C;

    i32 y = yMin1;
    const i32 apexX = -(B * yMin1) / twoA;
    i32 x1 = apexX;
    i32 x2 = apexX;
    i32 E1 = (A * x1 * x1) + (B * x1 * y) + C * (y * y) - F;
    i32 E2 = E1;
    i32 dx1 = (A * (2 * x1 + 1)) + (B * y);
    i32 dx2 = dx1;
    i32 dy1 = C * (2 * y + 1) + B * x1;
    i32 dy2 = dy1;

    const auto stepRight = [&](i32& e, i32& dx, i32& dy, i32& x) {
        e += dx;
        dx += twoA;
        dy += B;
        x += 1;
    };
    const auto stepLeft = [&](i32& e, i32& dx, i32& dy, i32& x) {
        dx -= twoA;
        e -= dx;
        dy -= B;
        x -= 1;
    };
    const auto stepDown = [&](i32& e, i32& dx, i32& dy, i32& x) {
        e += dy;
        dy += twoC;
        dx += B;
    };
    const auto seekInside = [&](i32& e, i32& dx, i32& dy, i32& x) {
        while (e > 0 && dx < 0) {
            stepRight(e, dx, dy, x);
        }
        while (e > 0 && dx > twoA) {
            stepLeft(e, dx, dy, x);
        }
        return e <= 0;
    };
    for (i32 i = yMax1; i >= 0; --i) {
        if (seekInside(E1, dx1, dy1, x1) && seekInside(E2, dx2, dy2, x2)) {
            while (E1 <= 0) {
                stepLeft(E1, dx1, dy1, x1);
            }
            stepRight(E1, dx1, dy1, x1);

            while (E2 <= 0) {
                stepRight(E2, dx2, dy2, x2);
            }
            stepLeft(E2, dx2, dy2, x2);

            drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, y + cy, x1 + cx, x2 + cx, color);
            drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, -y + cy, cx - x1, cx - x2, color);
        }
        stepDown(E1, dx1, dy1, x1);
        stepDown(E2, dx2, dy2, x2);
        ++y;
    }
}

template <typename RenderT, u8 FPSize, i32 ViewportWidth, i32 ViewportHeight, Vec3<FPSize> LightPos, bool Shaded>
[[NO_INLINE_ATTR]]
static constexpr void renderImposterSphere(
    RenderT& renderer,
    const Vec3<FPSize>& pos,
    const FixedPoint<FPSize> radius,
    const CompactProjection<FPSize>& proj,
    const u8 color
) {
    using Vec2 = Vec2<FPSize>;
    using Vec3 = Vec3<FPSize>;
    using FP = FixedPoint<FPSize>;

    if (pos.z <= FP::fromInt(0) || pos.z <= radius) {
        return;
    }

    const i32 halfH = ViewportHeight >> 1;

    const FP invZ = FP::fromInt(1) / pos.z;
    const FP scale = proj.focalLength * invZ;

    const Vec2 pos2d = proj.projectToScreen2D(pos, ViewportWidth, ViewportHeight);
    const i32 r = static_cast<i32>(radius * scale * FP::fromInt(halfH));
    const i32 cx = static_cast<i32>(pos2d.x);
    const i32 cy = static_cast<i32>(pos2d.y);
    if (r <= 0) {
        return;
    }

    if (cx + r < 0 || cx - r >= ViewportWidth || cy + r < 0 || cy - r >= ViewportHeight) {
        return;
    }

    i32 lx = 0, ly = 0, lz = 0;
    i32 rSq = 0;
    FP invR = FP::fromInt(0);
    FP invR255 = FP::fromInt(0);
    constexpr i32 kAmbient = 16;

    if constexpr (Shaded) {
        Vec3 toLight = LightPos - pos;
        Vec3 lightDir = toLight.normalize();
        lx = static_cast<i32>(lightDir.x * FP::fromInt(255));
        ly = static_cast<i32>(lightDir.y * FP::fromInt(255));
        lz = static_cast<i32>(lightDir.z * FP::fromInt(255));

        rSq = r * r;
        invR = FP::fromInt(1) / FP::fromInt(r);
        invR255 = FP::fromInt(255) / FP::fromInt(r);
    }

    auto drawSpan = [&](const i32 py, const i32 x0, const i32 x1) {
        if (py < 0 || py >= ViewportHeight) {
            return;
        }
        const i32 minX = std::max<i32>(0, x0);
        const i32 maxX = std::min(static_cast<i32>(ViewportWidth) - 1, x1);
        if (minX > maxX) {
            return;
        }

        if constexpr (!Shaded) {
            const i32 count = (maxX - minX) + 1;
            renderer.fill(minX, py, count, color);
        } else {
            const i32 dy = py - cy;
            // const i32 dySq = dy * dy;

            // Negate dy because screen +Y goes down while 3D +Y goes up
            const i32 ny = static_cast<i32>(FP::fromInt(-dy) * invR * FP::fromInt(255));
            const i32 nyTerm = ny * ly;

            for (i32 px = minX; px <= maxX; ++px) {
                const i32 dx = px - cx;
                // i dont think this entire block is needed? the spheres still look decent.
                /*const i32 distSq = dx * dx + dySq;

                // Map distSq / rSq to [0..255] for the nz lookup table
                const i32 lutIdx = std::min<i32>(255, (distSq * 255) / rSq);
                const int nz = kSphereNzLUT[lutIdx]; // [0..255] //TODO:
                const i32 rem = std::max<i32>(0, rSq - distSq);
                const i32 nz = -static_cast<i32>(FP::fromFloat(std::sqrt(static_cast<float>(rem))) * invR255);*/
                const i32 nz = -1;
                const i32 nx = static_cast<i32>(FP::fromInt(dx) * invR * FP::fromInt(255)); // [-255..255]

                i32 diffuse = (nx * lx + nyTerm + nz * lz) >> 8;
                if (diffuse < 0) {
                    diffuse = 0;
                }

                const i32 intensity = std::min<i32>(31, kAmbient + ((diffuse * (31 - kAmbient)) >> 8));
                renderer.setPixel(px, py, (intensity << 3) | (color & 0b111));
            }
        }
    };

    i32 x = r;
    i32 y = 0;
    i32 err = 1 - r;

    while (x >= y) {
        drawSpan(cy + y, cx - x, cx + x);
        if (y != 0) {
            drawSpan(cy - y, cx - x, cx + x);
        }

        if (err >= 0) {
            if (x != y) {
                drawSpan(cy + x, cx - y, cx + y);
                drawSpan(cy - x, cx - y, cx + y);
            }
            --x;
            err -= (x << 1);
        }

        y++;
        err += (y << 1) + 1;
    }
}

template <u8 FPSize>
static constexpr u8 computeCapColor(
    const Vec3<FPSize>& capCenter,
    const Vec3<FPSize>& capNormal, // -unitDir for start, +unitDir for end
    const Vec3<FPSize>& lightPos,
    const u8 color
) {
    using FP = FixedPoint<FPSize>;

    const Vec3<FPSize> lightDir = (lightPos - capCenter).normalize();
    FP ndotl = capNormal.dot(lightDir);
    if (ndotl < FP::fromInt(0)) {
        ndotl = FP::fromInt(0);
    }

    const FP ambient = FP::fromFloat(0.5f);
    const FP diffuse = FP::fromFloat(0.75f);

    i32 scale31 = static_cast<i32>((ambient + diffuse * ndotl) * FP::fromInt(31));
    if (scale31 > 31) {
        scale31 = 31;
    }

    return (scale31 << 3) | color;
}

template <u8 FPSize>
struct CylinderRenderData {
    using Vec3 = Vec3<FPSize>;
    using FP = FixedPoint<FPSize>;
    Vec3 p1;
    Vec3 p2;
    Vec3 p3;
    Vec3 p4;
    FP k1;
    FP k2;
};
template <u8 FPSize>
static constexpr Vec3<FPSize> kUnitY = Vec3<FPSize>::fromInts(0, 1, 0);
template <u8 FPSize>
static constexpr Vec3<FPSize> kUnitX = Vec3<FPSize>::fromInts(1, 0, 0);
template <u8 FPSize, i32 ViewportWidth, i32 ViewportHeight, Vec3<FPSize> LightPos, CompactProjection<FPSize> Projection>
[[NO_INLINE_ATTR]]
static constexpr bool prepareCylinderRenderData(
    CylinderRenderData<FPSize>& out,
    const Vec3<FPSize>& start,
    const Vec3<FPSize>& end,
    const FixedPoint<FPSize> radius,
    const FixedPoint<FPSize> screenspaceWidthExpansion
) {
    using FP = FixedPoint<FPSize>;
    using Vec = Vec3<FPSize>;

    Vec unitDir = end;
    unitDir -= start;
    unitDir.normalizeMut();

    Vec view = start;
    view += end;
    view /= 2;
    view = -view;

    Vec side;
    unitDir.crossInto(side, view);
    if (side.lengthSquared() < FP::fromFloat(0.001f)) {
        const Vec& sideways = (unitDir.y.abs() < FP::fromFloat(0.9f)) ? kUnitY<FPSize> : kUnitX<FPSize>;
        unitDir.crossInto(side, sideways);
    }
    side.normalizeMut();

    Vec nFront;
    side.crossInto(nFront, unitDir);
    if (nFront.dot(view) < FP::fromInt(0)) {
        nFront = -nFront;
    }

    const FP d = nFront.dot(view);
    if (d <= radius) {
        return false;
    }

    // reuse view (holds -middle) as lightDir = LightPos - middle
    view += LightPos;
    view.normalizeMut();
    out.k1 = side.dot(view);
    out.k2 = nFront.dot(view);

    const auto project = [](Vec& dst, const Vec& p) { Projection.projectToScreenInto(dst, p, ViewportWidth, ViewportHeight); };

    const FP a = radius / d;
    const FP uMax = (FP::fromInt(1) - a * a).sqrt();

    nFront *= (radius * a);  // towardCamera
    side *= (radius * uMax); // sideways

    // reuse view here as well
    nFront -= side; // leftOffset = towardCamera - sideways
    view = start;
    view += nFront;
    project(out.p1, view);
    view = end;
    view += nFront;
    project(out.p3, view);

    nFront += side;
    nFront += side; // rightOffset = leftOffset + 2 * sideways
    view = start;
    view += nFront;
    project(out.p2, view);
    view = end;
    view += nFront;
    project(out.p4, view);

    if (out.p1.x < out.p3.x) {
        out.p1.x -= screenspaceWidthExpansion;
        out.p2.x -= screenspaceWidthExpansion;
        out.p3.x += screenspaceWidthExpansion;
        out.p4.x += screenspaceWidthExpansion;
    } else {
        out.p1.x += screenspaceWidthExpansion;
        out.p2.x += screenspaceWidthExpansion;
        out.p3.x -= screenspaceWidthExpansion;
        out.p4.x -= screenspaceWidthExpansion;
    }

    out.p1.z = -uMax;
    out.p2.z = uMax;
    out.p4.z = uMax;
    out.p3.z = -uMax;

    return true;
}
template <
    typename RenderT,
    u8 FPSize,
    i32 ViewportWidth,
    i32 ViewportHeight,
    CompactProjection<FPSize> Projection,
    Vec3<FPSize> LightPos,
    bool Shaded>
[[NO_INLINE_ATTR]]
static constexpr void render3DCylinder(
    RenderT& renderer,
    const Vec3<FPSize>& start,
    const Vec3<FPSize>& end,
    const FixedPoint<FPSize> radius,
    const FixedPoint<FPSize> screenspaceWidthExpansion,
    const u8 color
) {
    CylinderRenderData<FPSize> cylinderRenderData;

    if (!prepareCylinderRenderData<FPSize, ViewportWidth, ViewportHeight, LightPos, Projection>(
            cylinderRenderData,
            start,
            end,
            radius,
            screenspaceWidthExpansion
        )) {
        return;
    }

    if constexpr (Shaded) {
        renderQuadShaded<RenderT, FPSize, ViewportWidth, ViewportHeight>(
            renderer,
            cylinderRenderData.p1,
            cylinderRenderData.p2,
            cylinderRenderData.p4,
            cylinderRenderData.p3,
            cylinderRenderData.k1,
            cylinderRenderData.k2,
            color
        );
    } else {
        renderQuad<RenderT, FPSize, ViewportWidth, ViewportHeight>(
            renderer,
            cylinderRenderData.p1,
            cylinderRenderData.p2,
            cylinderRenderData.p4,
            cylinderRenderData.p3,
            color
        );
    }
}
} // namespace Renderer
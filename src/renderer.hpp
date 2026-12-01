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
template <typename RenderT, u32 ViewportWidth, u32 ViewportHeight>
static constexpr u32 drawHorizontalLine(RenderT& renderer, const i32 y, i32 xStart, i32 xEnd, const u16 color565) {
    if (xEnd < xStart) {
        std::swap(xStart, xEnd);
    }
    const i32 height = ViewportHeight;
    if (y < 0 || y >= height) {
        return 0;
    }
    xStart = std::max<i32>(xStart, 0);
    xEnd = std::min(xEnd, static_cast<i32>(ViewportWidth) - 1);
    if (xStart > xEnd) {
        return 0;
    }

    renderer.fill(xStart, y, xEnd - xStart + 1, color565);
    return xEnd - xStart + 1;
}

[[NO_INLINE_ATTR]]
static constexpr u16 shadeRGB565(const u16 color, const i32 scale256) {
    const u32 r = (((color >> 11) & 0x1F) * scale256) >> 8;
    const u32 g = (((color >> 5) & 0x3F) * scale256) >> 8;
    const u32 b = ((color & 0x1F) * scale256) >> 8;

    return static_cast<u16>((r << 11) | (g << 5) | b);
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight, bool Shaded>
[[gnu::noinline]] static constexpr u32 renderTriangle(
    RenderT& renderer,
    const Vec3<FPSize>& v1In,
    const Vec3<FPSize>& v2In,
    const Vec3<FPSize>& v3In,
    const u16 color565,
    FixedPoint<FPSize> k1 = FixedPoint<FPSize>::fromInt(0),
    FixedPoint<FPSize> k2 = FixedPoint<FPSize>::fromInt(0)
) {
    using FP = FixedPoint<FPSize>;
    //Vec3<FPSize> v1 = v1In, v2 = v2In, v3 = v3In;
    const FP zero = FP::fromInt(0);
    const FP one = FP::fromInt(1);
    const FP half = FP::fromFloat(0.5f);
    const FP ambient = half;
    const FP diffuse = FP::fromFloat(0.75f);
    const FP scale = FP::fromInt(256);

    const Vec3<FPSize>* p1 = &v1In;
    const Vec3<FPSize>* p2 = &v2In;
    const Vec3<FPSize>* p3 = &v3In;
    if (p1->y > p2->y) std::swap(p1, p2);
    if (p2->y > p3->y) std::swap(p2, p3);
    if (p1->y > p2->y) std::swap(p1, p2);
    Vec3<FPSize> v1 = *p1;
    Vec3<FPSize> v2 = *p2;
    Vec3<FPSize> v3 = *p3;
    /*if (v1.y > v2.y)
        std::swap(v1, v2);
    if (v2.y > v3.y)
        std::swap(v2, v3);
    if (v1.y > v2.y)
        std::swap(v1, v2);*/

    const FP dx12 = v2.x - v1.x;
    const FP dy12 = v2.y - v1.y;
    const FP dx13 = v3.x - v1.x;
    const FP dy13 = v3.y - v1.y;
    const FP area2 = dx12 * dy13 - dx13 * dy12;
    if (area2 == zero) {
        return 0;
    }

    const FP longSlope = dx13 / dy13;

    FP du = zero;
    if constexpr (Shaded) {
        du = ((v2.z - v1.z) * dy13 - (v3.z - v1.z) * dy12) / area2;
    }

    const auto pixelBoundary = [half](FP edge) { return static_cast<i32>((edge - half).ceil()); };

    u32 pixelsDrawn = 0;

    const auto drawHalf = [&](const Vec3<FPSize>& top, const Vec3<FPSize>& bottom) {
        const i32 yBegin = std::max<i32>(0, pixelBoundary(top.y));
        const i32 yEnd = std::min(static_cast<i32>(ViewportHeight), pixelBoundary(bottom.y));
        if (yBegin >= yEnd)
            return;

        const FP sampleY = FP::fromInt(yBegin) + half;
        const FP dy = bottom.y - top.y;
        const FP shortSlope = (bottom.x - top.x) / dy;

        FP xShort = top.x + shortSlope * (sampleY - top.y);
        FP xLong = v1.x + longSlope * (sampleY - v1.y);

        FP uShort = zero;
        FP uSlope = zero;
        if constexpr (Shaded) {
            uSlope = (bottom.z - top.z) / dy;
            uShort = top.z + uSlope * (sampleY - top.y);
        }

        for (i32 y = yBegin; y < yEnd; ++y) {
            const i32 xBegin = std::max<i32>(0, pixelBoundary(std::min(xShort, xLong)));
            const i32 xEnd = std::min(static_cast<i32>(ViewportWidth), pixelBoundary(std::max(xShort, xLong)));

            if (xBegin < xEnd) {
                if constexpr (Shaded) {
                    FP u = uShort + du * (FP::fromInt(xBegin) + half - xShort);
                    for (i32 x = xBegin; x < xEnd; ++x) {
                        const FP clampedU = std::clamp(u, -one, one);
                        const FP w = (one - clampedU * clampedU).sqrt();
                        const FP ndotl = std::max(zero, clampedU * k1 + w * k2);
                        const i32 intensity = std::min<i32>(256, static_cast<i32>((ambient + diffuse * ndotl) * scale));

                        renderer.setPixel(x, y, shadeRGB565(color565, intensity));
                        u += du;
                    }
                    pixelsDrawn += static_cast<u32>(xEnd - xBegin);
                } else {
                    pixelsDrawn += drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, y, xBegin, xEnd - 1, color565);
                }
            }

            xShort += shortSlope;
            xLong += longSlope;
            if constexpr (Shaded)
                uShort += uSlope;
        }
    };

    drawHalf(v1, v2);
    drawHalf(v2, v3);
    return pixelsDrawn;
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight>
static constexpr u32
renderQuad(RenderT& renderer, const Vec3<FPSize> v1, const Vec3<FPSize>& v2, const Vec3<FPSize>& v3, const Vec3<FPSize>& v4, const u16 color565) {
    return renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, false>(renderer, v1, v2, v3, color565) +
           renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, false>(renderer, v1, v3, v4, color565);
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight>
static constexpr u32 renderQuadShaded(
    RenderT& renderer,
    Vec3<FPSize> v1,
    const FixedPoint<FPSize> u1,
    Vec3<FPSize> v2,
    const FixedPoint<FPSize> u2,
    Vec3<FPSize> v3,
    const FixedPoint<FPSize> u3,
    Vec3<FPSize> v4,
    const FixedPoint<FPSize> u4,
    const FixedPoint<FPSize> k1,
    const FixedPoint<FPSize> k2,
    const u16 color565
) {
    v1.z = u1;
    v2.z = u2;
    v3.z = u3;
    v4.z = u4;
    return renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, true>(renderer, v1, v2, v3, color565, k1, k2) +
           renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, true>(renderer, v1, v3, v4, color565, k1, k2);
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight>
static constexpr u32 fillRotatedOval(
    RenderT& renderer,
    const i32 cx,
    const i32 cy,
    const FixedPoint<FPSize> rx,
    const FixedPoint<FPSize> ry,
    const FixedPoint<FPSize> cosVal,
    const FixedPoint<FPSize> sinVal,
    const u16 color565
) {
    static_assert(FPSize >= 8 && FPSize <= 15, "sin/cos products below assume Q8..Q15");
    if constexpr (AssertConfigs::kFillRotatedOvalAssert) {
        assert(rx < 70 && ry < 70 && rx >= 0 && ry >= 0);
    }
    if (rx <= 0 || ry <= 0 || rx > 16000 || ry > 16000) {
        return 0;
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
    u32 drawnPixels = 0;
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

            drawnPixels += drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, y + cy, x1 + cx, x2 + cx, color565);
            drawnPixels += drawHorizontalLine<RenderT, ViewportWidth, ViewportHeight>(renderer, -y + cy, cx - x1, cx - x2, color565);
        }
        stepDown(E1, dx1, dy1, x1);
        stepDown(E2, dx2, dy2, x2);
        ++y;
    }
    return drawnPixels;
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight, bool Shaded>
static constexpr u32 renderImposterSphere(
    RenderT& renderer,
    const Vec3<FPSize>& pos,
    const FixedPoint<FPSize> radius,
    const CompactProjection<FPSize>& proj,
    const u16 color565,
    const Vec3<FPSize>& lightPos
) {
    using Vec2 = Vec2<FPSize>;
    using Vec3 = Vec3<FPSize>;
    using FP = FixedPoint<FPSize>;

    // 1. Near-plane cull
    if (pos.z <= FP::fromInt(0) || pos.z <= radius) {
        return 0;
    }

    const i32 halfH = ViewportHeight >> 1;

    // 2. Project 3D center and radius to 2D screen space
    const FP invZ = FP::fromInt(1) / pos.z;
    const FP scale = proj.focalLength * invZ;

    const Vec2 pos2d = proj.projectToScreen2D(pos, ViewportWidth, ViewportHeight);
    const i32 r = static_cast<i32>(radius * scale * FP::fromInt(halfH));
    const i32 cx = static_cast<i32>(pos2d.x);
    const i32 cy = static_cast<i32>(pos2d.y);
    if (r <= 0) {
        return 0;
    }

    if (cx + r < 0 || cx - r >= ViewportWidth || cy + r < 0 || cy - r >= ViewportHeight) {
        return 0;
    }

    i32 lx = 0, ly = 0, lz = 0;
    i32 rSq = 0;
    FP invR = FP::fromInt(0);
    FP invR255 = FP::fromInt(0);
    constexpr i32 kAmbient = 130;

    if constexpr (Shaded) {
        Vec3 toLight = lightPos - pos;
        Vec3 lightDir = toLight.normalize();
        lx = static_cast<i32>(lightDir.x * FP::fromInt(255));
        ly = static_cast<i32>(lightDir.y * FP::fromInt(255));
        lz = static_cast<i32>(lightDir.z * FP::fromInt(255));

        rSq = r * r;
        invR = FP::fromInt(1) / FP::fromInt(r);
        invR255 = FP::fromInt(255) / FP::fromInt(r);
    }

    u32 pixelsDrawn = 0;

    auto drawSpan = [&](const i32 py, const i32 x0, const i32 x1) {
        if (py < 0 || py >= ViewportHeight)
            {return;}
        const i32 minX = std::max<i32>(0, x0);
        const i32 maxX = std::min(static_cast<i32>(ViewportWidth) - 1, x1);
        if (minX > maxX)
           { return;}

        if constexpr (!Shaded) {
            const i32 count = (maxX - minX) + 1;
            renderer.fill(minX, py, count, color565);
            pixelsDrawn += static_cast<u32>(count);
        } else {
            const i32 dy = py - cy;
            const i32 dySq = dy * dy;

            // Negate dy because screen +Y goes down while 3D +Y goes up
            const i32 ny = static_cast<i32>(FP::fromInt(-dy) * invR * FP::fromInt(255));
            const i32 nyTerm = ny * ly;

            for (i32 px = minX; px <= maxX; ++px) {
                const i32 dx = px - cx;
                const i32 distSq = dx * dx + dySq;

                // Map distSq / rSq to [0..255] for the nz lookup table
                const i32 lutIdx = std::min<i32>(255, (distSq * 255) / rSq);
                // const int nz = kSphereNzLUT[lutIdx]; // [0..255] //TODO:
                const i32 rem = std::max<i32>(0, rSq - distSq);
                //const i32 nz = -static_cast<i32>(FP::fromFloat(std::sqrt(static_cast<float>(rem))) * invR255); //TODO!!!!!!!!!
                const i32 nz = -1;
                const i32 nx = static_cast<i32>(FP::fromInt(dx) * invR * FP::fromInt(255)); // [-255..255]

                i32 diffuse = (nx * lx + nyTerm + nz * lz) >> 8;
                if (diffuse < 0)
                    {diffuse = 0;}

                const i32 intensity = std::min<i32>(255, kAmbient + ((diffuse * (255 - kAmbient)) >> 8));
                renderer.setPixel(px, py, shadeRGB565(color565, intensity));
            }

            pixelsDrawn += static_cast<u32>((maxX - minX) + 1);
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

    return pixelsDrawn;
}

template <u8 FPSize>
static constexpr u16 computeCapColor(
    const Vec3<FPSize>& capCenter,
    const Vec3<FPSize>& capNormal, // -unitDir for start, +unitDir for end
    const Vec3<FPSize>& lightPos,
    const u16 baseColor565
) {
    using FP = FixedPoint<FPSize>;

    const Vec3<FPSize> lightDir = (lightPos - capCenter).normalize();
    FP ndotl = capNormal.dot(lightDir);
    if (ndotl < FP::fromInt(0))
        {ndotl = FP::fromInt(0);}

    const FP ambient = FP::fromFloat(0.5f);
    const FP diffuse = FP::fromFloat(0.75f);

    i32 scale256 = static_cast<i32>((ambient + diffuse * ndotl) * FP::fromInt(256));
    if (scale256 > 256)
       { scale256 = 256;}

    return shadeRGB565(baseColor565, scale256);
}

template <typename RenderT, u8 FPSize, u32 ViewportWidth, u32 ViewportHeight, CompactProjection<FPSize> Projection, bool Shaded>
static constexpr u32 render3DCylinder(
    RenderT& renderer,
    const Vec3<FPSize>& start,
    const Vec3<FPSize>& end,
    const FixedPoint<FPSize> radius,
    const Vec3<FPSize>& lightPos,
    const FixedPoint<FPSize> screenspaceWidthExpansion,
    const u16 color565
) {
    using Vec = Vec3<FPSize>;
    using Vec2 = Vec2<FPSize>;
    using FP = FixedPoint<FPSize>;
    const Vec dir = end - start;
    const Vec unitDir = dir.normalize();

    const Vec middle = (start + end) / 2;

    const Vec view = -middle;
    Vec side = unitDir.cross(view);
    if (side.lengthSquared() < FP::fromFloat(0.001f)) {
        const Vec fallback = (unitDir.y.abs() < FP::fromFloat(0.9f)) ? Vec::fromInts(0, 1, 0) : Vec::fromInts(1, 0, 0);
        side = unitDir.cross(fallback);
    }
    const Vec s = side.normalize();

    const Vec lightDir = (lightPos - middle).normalize();
    Vec nFront = s.cross(unitDir);
    if (nFront.dot(view) < FP::fromInt(0)) {
        nFront = -nFront;
    }
    const FP K1 = s.dot(lightDir);
    const FP K2 = nFront.dot(lightDir);

    const Vec dist = s * radius;
    const Vec p1 = start - dist;
    const Vec p2 = start + dist;
    const Vec p3 = end - dist;
    const Vec p4 = end + dist;

    const Vec majorRadiusVec = dist;
    const Vec minorRadiusVec = unitDir.cross(s) * radius;

    const FP zero = FP::fromInt(0);
    const FP one = FP::fromInt(1);

    const Vec startNormal = -unitDir;
    const Vec endNormal = unitDir;
    const bool startFacesCamera = startNormal.dot(-start) > zero;
    const bool endFacesCamera = endNormal.dot(-end) > zero;

    const auto drawEndpoint = [&](const Vec& endpoint, const u32 capColor) {
        const Vec2 center = Projection.projectToScreen2D(endpoint, ViewportWidth, ViewportHeight);
        const Vec2 majorAxis = Projection.projectToScreen2D(endpoint + majorRadiusVec, ViewportWidth, ViewportHeight) - center;
        const Vec2 minorAxis = Projection.projectToScreen2D(endpoint + minorRadiusVec, ViewportWidth, ViewportHeight) - center;
        const Vec2 dir2D = majorAxis.normalize();
        const i32 cx = static_cast<i32>(center.x);
        const i32 cy = static_cast<i32>(center.y);

        const FP r1 = majorAxis.x * dir2D.x + majorAxis.y * dir2D.y;
        const FP r2 = (minorAxis.x * (-dir2D.y) + minorAxis.y * dir2D.x).abs();
        return fillRotatedOval<RenderT, FPSize, ViewportWidth, ViewportHeight>(renderer, cx, cy, r1, r2, dir2D.x, dir2D.y, capColor);
    };

    u32 drawnPixels = 0;
    const FP d = nFront.dot(view);

    if (d > radius) {
        const FP a = radius / d;
        const FP uMax = (one - a * a).sqrt();

        const Vec towardCamera = nFront * (radius * a);
        const Vec sideways = s * (radius * uMax);
        const Vec leftOffset = towardCamera - sideways;
        const Vec rightOffset = towardCamera + sideways;

        const auto project = [&](const Vec& p) { return Projection.projectToScreen2D(p, ViewportWidth, ViewportHeight); };

        Vec2 p1 = project(start + leftOffset);
        Vec2 p2 = project(start + rightOffset);
        Vec2 p3 = project(end + leftOffset);
        Vec2 p4 = project(end + rightOffset);

        if (p1.x < p3.x) {
            p1.x -= screenspaceWidthExpansion;
            p2.x -= screenspaceWidthExpansion;
            p3.x += screenspaceWidthExpansion;
            p4.x += screenspaceWidthExpansion;
        } else {
            p1.x += screenspaceWidthExpansion;
            p2.x += screenspaceWidthExpansion;
            p3.x -= screenspaceWidthExpansion;
            p4.x -= screenspaceWidthExpansion;
        }

        if constexpr (Shaded) {
            drawnPixels += renderQuadShaded<RenderT, FPSize, ViewportWidth, ViewportHeight>(
                renderer,
                Vec::fromVec2(p1),
                -uMax,
                Vec::fromVec2(p2),
                uMax,
                Vec::fromVec2(p4),
                uMax,
                Vec::fromVec2(p3),
                -uMax,
                K1,
                K2,
                color565
            );
        } else {
            drawnPixels += renderQuad<RenderT, FPSize, ViewportWidth, ViewportHeight>(
                renderer,
                Vec::fromVec2(p1),
                Vec::fromVec2(p2),
                Vec::fromVec2(p4),
                Vec::fromVec2(p3),
                color565
            );
        }

        const auto withU = [](const Vec2& point, FP u) {
            Vec vertex = Vec::fromVec2(point);
            vertex.z = u;
            return vertex;
        };

        const auto drawRim = [&renderer, &s, radius, &nFront, uMax, &drawnPixels, color565, K1, K2](const Vec& endpoint, const Vec2& left, const Vec2& right) {
            const auto rimVertex = [&](FP u) {
                const FP w = (FP::fromInt(1) - u * u).sqrt();
                const Vec offset = (s * u + nFront * w) * radius;
                Vec3 projected = Projection.projectToScreen(endpoint + offset, ViewportWidth, ViewportHeight);
                projected.z = u;
                return projected;
            };

            const FP inner = uMax * FP::fromFloat(0.5f);
            const FP outer = uMax * FP::fromFloat(0.8660254f);

            Vec3 leftWithU = Vec::fromVec2(left);
            leftWithU.z = -uMax;

            Vec3 rightWithU = Vec::fromVec2(right);
            rightWithU.z = uMax;

            const Vec rim[] = {
                leftWithU,
                rimVertex(-outer),
                rimVertex(-inner),
                rimVertex(FP::fromInt(0)),
                rimVertex(inner),
                rimVertex(outer),
                rightWithU
            };

            for (i32 i = 1; i < 6; ++i) {
                drawnPixels += renderTriangle<RenderT, FPSize, ViewportWidth, ViewportHeight, true>(
                    renderer,
                    rim[0],
                    rim[i],
                    rim[i + 1],
                    color565,
                    K1,
                    K2
                );
            }
        };

        if (!startFacesCamera) {
            drawRim(start, p1, p2);
        }
        if (!endFacesCamera) {
            drawRim(end, p3, p4);
        }
    }

    if (startFacesCamera) {
        drawnPixels += drawEndpoint(start, computeCapColor(start, startNormal, lightPos, color565));
    }
    if (endFacesCamera) {
        drawnPixels += drawEndpoint(end, computeCapColor(end, endNormal, lightPos, color565));
    }

    return drawnPixels;
}
} // namespace Renderer
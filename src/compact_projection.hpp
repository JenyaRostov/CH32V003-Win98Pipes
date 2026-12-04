#pragma once
#include "fixed_point.hpp"
#include "vec.hpp"

template <u8 FPSize>
struct CompactProjection {
    using FP = FixedPoint<FPSize>;
    const FP scaleX; // focalLength / aspect
    const FP scaleY; // focalLength
    const FP zScale; // (zFar + zNear) / (zFar - zNear)
    const FP zOffset; // (-2 * zFar * zNear) / (zFar - zNear)
    const FP focalLength;

    constexpr static CompactProjection create(const FP focalLength, const FP aspect, const FP zNear, const FP zFar, const FP zoom) {
        const FP range = zFar - zNear;
        const FP two = FP::fromInt(2);
        const FP effectiveFocal = focalLength * zoom;

        return {
            .scaleX = effectiveFocal / aspect,
            .scaleY = effectiveFocal,
            .zScale = (zFar + zNear) / range,
            .zOffset = (FP::fromInt(0) - (two * zFar * zNear)) / range,
            .focalLength = effectiveFocal,
        };
    }

    constexpr Vec3<FPSize> projectToNDC(const Vec3<FPSize>& v) const {
        return {
            (v.x * scaleX) / v.z,
            (v.y * scaleY) / v.z,
            ((v.z * zScale) + zOffset) / v.z
        };
    }

    [[NO_INLINE_ATTR]]
    constexpr Vec3<FPSize> projectToScreen(const Vec3<FPSize>& v, const int viewportWidth, const int viewportHeight) const {
        const FP invZ = FP::fromInt(1) / v.z;
        const FP one = FP::fromInt(1);
        const FP half = FP::fromFloat(0.5f);

        return {
            (((v.x * scaleX) * invZ) + one) * half * FP::fromInt(viewportWidth),
            (one - ((v.y * scaleY) * invZ)) * half * FP::fromInt(viewportHeight), // Flipped for +Y up
            ((v.z * zScale) + zOffset) * invZ
        };
    }

    [[NO_INLINE_ATTR]]
    constexpr void projectToScreenInto(Vec3<FPSize>& dst, const Vec3<FPSize>& v, const int viewportWidth, const int viewportHeight) const {
        const FP invZ = FP::fromInt(1) / v.z;
        const FP one = FP::fromInt(1);
        const FP half = FP::fromFloat(0.5f);

        dst.x = (((v.x * scaleX) * invZ) + one) * half * FP::fromInt(viewportWidth);
        dst.y = (one - ((v.y * scaleY) * invZ)) * half * FP::fromInt(viewportHeight); // Flipped for +Y up
        dst.z = ((v.z * zScale) + zOffset) * invZ;
    }

    [[NO_INLINE_ATTR]]
    constexpr Vec2<FPSize> projectToScreen2D(const Vec3<FPSize>& v, const int viewportWidth, const int viewportHeight) const {
        const FP invZ = FP::fromInt(1) / v.z;
        const FP one = FP::fromInt(1);
        const FP half = FP::fromFloat(0.5f);

        return {
            (((v.x * scaleX) * invZ) + one) * half * FP::fromInt(viewportWidth),
            (one - ((v.y * scaleY) * invZ)) * half * FP::fromInt(viewportHeight), // Flipped for +Y up
        };
    }
};
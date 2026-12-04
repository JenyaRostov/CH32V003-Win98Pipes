#pragma once
#include "fixed_point.hpp"
#include <cmath>
template <u8 FPSize>
struct Vec2;
template <u8 FPSize>
struct Vec3 {
    using FP = FixedPoint<FPSize>;
    FP x, y, z;

    constexpr static Vec3 fromInts(int x, int y, int z) {
        return Vec3{FP::fromInt(x), FP::fromInt(y), FP::fromInt(z)};
    }

    constexpr static Vec3 fromFloats(float x, float y, float z) {
        return Vec3{FP::fromFloat(x), FP::fromFloat(y), FP::fromFloat(z)};
    }

    constexpr static Vec3 fromFPs(FP x, FP y, FP z) {
        return Vec3{.x = x, .y = y, .z = z};
    }

    constexpr static Vec3 fromVec2(const Vec2<FPSize> vec2) {
        return Vec3{.x = vec2.x, .y = vec2.y, .z = FP::fromInt(0)};
    }

    constexpr static Vec3 fromVec2(const Vec2<FPSize> vec2, const FP z) {
        return Vec3{.x = vec2.x, .y = vec2.y, .z = z};
    }

    constexpr static Vec3 fromVec2(const Vec2<FPSize> vec2, const float z) {
        return Vec3{.x = vec2.x, .y = vec2.y, .z = FP::fromFloat(z)};
    }

    constexpr static Vec3 fromVec2(const Vec2<FPSize> vec2, const i32 z) {
        return Vec3{.x = vec2.x, .y = vec2.y, .z = FP::fromInt(z)};
    }


    constexpr Vec3 operator+(const Vec3 other) const {
        return {.x = x + other.x, .y = y + other.y, .z = z + other.z};
    }

    constexpr Vec3 operator-(const Vec3 other) const {
        return {.x = x - other.x, .y = y - other.y, .z = z - other.z};
    }

    constexpr Vec3 operator-() const {
        return {.x = -x, .y = -y, .z = -z};
    }


    constexpr Vec3 operator*(const FP other) const {
        return {.x = x * other, .y = y * other, .z = z * other};
    }

    constexpr void operator*=(const FP other) {
        x *= other;
        y *= other;
        z *= other;
    }

    //TODO: optimize this into FP bitshift
    constexpr Vec3 operator/(const Vec3 other) const {
        return {.x = x / other.x, .y = y / other.y, .z = z / other.z};
    }

    //TODO: optimize this into FP bitshift
    constexpr Vec3 operator/(const FP other) const {
        return {.x = x / other, .y = y / other, .z = z / other};
    }

    //TODO: optimize this into FP bitshift
    constexpr Vec3 operator/(const i32 other) const {
        const FP fp = FP::fromInt(other);
        return {.x = x / fp, .y = y / fp, .z = z / fp};
    }

    constexpr void operator/=(const i32 other) {
        const FP fp = FP::fromInt(other);
        x /= fp;
        y /= fp;
        z /= fp;
    }

    constexpr void operator+=(const Vec3& other) {
        x += other.x;
        y += other.y;
        z += other.z;
    }

    constexpr void operator-=(const Vec3& other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
    }

    [[NO_INLINE_ATTR]]
    constexpr FP dot(const Vec3& other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    [[NO_INLINE_ATTR]]
    constexpr Vec3 cross(const Vec3& other) const {
        return {
            .x = y * other.z - z * other.y,
            .y = z * other.x - x * other.z,
            .z = x * other.y - y * other.x
        };
    }

    //this assumes NO ALIASING
    [[NO_INLINE_ATTR]]
    constexpr void crossInto(Vec3& __restrict dst, const Vec3& __restrict other) const {
        dst.x = y * other.z - z * other.y;
        dst.y = z * other.x - x * other.z;
        dst.z = x * other.y - y * other.x;
    }

    [[nodiscard]]
    constexpr Vec3 abs() const {
        return {.x = x.abs(), .y = y.abs(), .z = z.abs()};
    }

    [[nodiscard]]
    constexpr FP lengthSquared() const {
        return x * x + y * y + z * z;
    }

    [[NO_INLINE_ATTR]]
    constexpr void normalizeMut() {
        constexpr int Frac = FPSize;
        static_assert(Frac <= 16, "FracPart > 16 overflows u32 during normalization");

        const i32 xRaw = x.raw();
        const i32 yRaw = y.raw();
        const i32 zRaw = z.raw();

        // Safe 32-bit unsigned abs (avoids INT32_MIN UB without i64)
        u32 ax = xRaw < 0 ? 0u - static_cast<u32>(xRaw) : static_cast<u32>(xRaw);
        u32 ay = yRaw < 0 ? 0u - static_cast<u32>(yRaw) : static_cast<u32>(yRaw);
        u32 az = zRaw < 0 ? 0u - static_cast<u32>(zRaw) : static_cast<u32>(zRaw);

        const u32 maxBits = ax | ay | az;
        if (maxBits == 0) {
            return;
        }

        const int shift = __builtin_clz(maxBits) - 17;
        if (shift > 0) {
            ax <<= shift;
            ay <<= shift;
            az <<= shift;
        } else if (shift < 0) {
            ax >>= -shift;
            ay >>= -shift;
            az >>= -shift;
        }

        const u32 lenSq = (ax * ax) + (ay * ay) + (az * az);
        const u32 len = fastISqrt(lenSq);

        const i32 xNorm = static_cast<i32>((ax << Frac) / len);
        const i32 yNorm = static_cast<i32>((ay << Frac) / len);
        const i32 zNorm = static_cast<i32>((az << Frac) / len);

        x = FP(xRaw < 0 ? -xNorm : xNorm);
        y = FP(yRaw < 0 ? -yNorm : yNorm);
        z = FP(zRaw < 0 ? -zNorm : zNorm);
    }

    [[nodiscard]] constexpr Vec3 normalize() const {
        Vec3 copy = *this;
        copy.normalizeMut();
        return copy;
    }

    [[nodiscard]] constexpr FP length() const {
        return lengthSquared().sqrt();
    }

    [[nodiscard]] constexpr bool isZero() const {
        return x == 0 && y == 0 && z == 0;
    }
};

template<typename T>
struct IVec3;
using PackedIVec3 = IVec3<i8>;
using FastIVec3 = IVec3<i32>;

template <typename Storage>
struct IVec3 {
    Storage x, y, z;

    static constexpr IVec3 fromInts(const Storage x, const Storage y, const Storage z) {
        return IVec3{.x = x, .y = y, .z = z};
    }

    constexpr FastIVec3 toFast() const {
        return {.x = static_cast<i32>(x), .y = static_cast<i32>(y), .z = static_cast<i32>(z)};
    }

    constexpr PackedIVec3 toPacked() const {
        return {.x = static_cast<i8>(x), .y = static_cast<i8>(y), .z = static_cast<i8>(z)};
    }
    IVec3 operator+(const IVec3& other) const {
        return {.x = x + other.x, .y = y + other.y, .z = z + other.z};
    }

    void operator+=(const IVec3& other) {
        x += other.x;
        y += other.y;
        z += other.z;
    }

    IVec3 operator-(const IVec3& other) const {
        return {.x = x - other.x, .y = y - other.y, .z = z - other.z};
    }

    IVec3 operator-() const {
        return {.x = -x, .y = -y, .z = -z};
    }

    IVec3 operator*(const Storage other) const {
        return {.x = x * other, .y = y * other, .z = z * other};
    }

    IVec3 operator/(const IVec3& other) const {
        return {.x = x / other.x, .y = y / other.y, .z = z / other.z};
    }

    IVec3 operator/(const Storage other) const {
        return {.x = x / other, .y = y / other, .z = z / other};
    }

    constexpr auto operator<=>(const IVec3& other) const = default;

    Storage dot(const IVec3& other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    IVec3 cross(const IVec3& other) const {
        return {
            .x = y * other.z - z * other.y,
            .y = z * other.x - x * other.z,
            .z = x * other.y - y * other.x
        };
    }

    IVec3 abs() const {
        return {.x = std::abs(x), .y = std::abs(y), .z = std::abs(z)};
    }

    Storage lengthSquared() const {
        return x * x + y * y + z * z;
    }

    [[gnu::noinline]] IVec3 normalize() const {
        i32 xRaw = x.raw();
        i32 yRaw = y.raw();
        i32 zRaw = z.raw();

        const u32 ax = std::abs(xRaw);
        const u32 ay = std::abs(yRaw);
        const u32 az = std::abs(zRaw);

        const u32 maxBits = ax | ay | az;
        if (maxBits == 0) {
            return {.x = 0, .y = 0, .z = 0};
        }

        int shift = __builtin_clz(maxBits) - 17;
        if (shift > 0) {
            xRaw <<= shift;
            yRaw <<= shift;
            zRaw <<= shift;
        } else if (shift < 0) {
            xRaw >>= -shift;
            yRaw >>= -shift;
            zRaw >>= -shift;
        }

        const u32 lenSq = static_cast<u32>(xRaw * xRaw) +
                 static_cast<u32>(yRaw * yRaw) +
                 static_cast<u32>(zRaw * zRaw);
        const u32 len = fastISqrt(lenSq);
        const i32 ilen = static_cast<i32>(len);
        const i32 xNorm = (xRaw << 12) / ilen;
        const i32 yNorm = (yRaw << 12) / ilen;
        const i32 zNorm = (zRaw << 12) / ilen;

        return {.x = xNorm, .y = yNorm, .z = zNorm};
    }

    Storage length() const {
        return fastISqrt(lengthSquared());
    }

    bool isZero() const {
        return x == 0 && y == 0 && z == 0;
    }

    constexpr static IVec3 unitX() { return {.x = 1, .y = 0, .z = 0}; }
    constexpr static IVec3 unitY() { return {.x = 0, .y = 1, .z = 0}; }
    constexpr static IVec3 unitZ() { return {.x = 0, .y = 0, .z = 1}; }
    constexpr static IVec3 zero() { return {.x = 0, .y = 0, .z = 0}; }
};


template <u8 FPSize>
struct Vec2 {
    using FP = FixedPoint<FPSize>;
    FP x, y;

    static Vec2 fromInts(int x, int y) {
        return Vec2{FP::fromInt(x), FP::fromInt(y)};
    }

    constexpr static Vec2 fromFPs(FP x, FP y) {
        return Vec2{.x = x, .y = y};
    }

    constexpr Vec2 operator+(const Vec2 other) const {
        return {.x = x + other.x, .y = y + other.y};
    }

    constexpr Vec2 operator-(const Vec2 other) const {
        return {.x = x - other.x, .y = y - other.y};
    }

    constexpr Vec2 operator-() const {
        return {.x = -x, .y = -y};
    }

    constexpr Vec2 operator*(const FP other) const {
        return {.x = x * other, .y = y * other};
    }

    //TODO: optimize this into FP bitshift
    Vec2 operator/(const Vec2 other) const {
        return {.x = x / other.x, .y = y / other.y};
    }

    //TODO: optimize this into FP bitshift
    Vec2 operator/(const FP other) const {
        return {.x = x / other, .y = y / other};
    }

    //TODO: optimize this into FP bitshift
    Vec2 operator/(const i32 other) const {
        const FP fp = FP::fromInt(other);
        return {.x = x / fp, .y = y / fp};
    }

    FP dot(const Vec2& other) const {
        return x * other.x + y * other.y;
    }

    Vec2 abs() const {
        return {.x = x.abs(), .y = y.abs()};
    }

    FP cross(const Vec2& other) const {
        return x * other.y - y * other.x;
    }

    FP lengthSquared() const {
        return x * x + y * y;
    }

    u32 lengthSquaredInt() const {
        const u32 xI = static_cast<u32>(static_cast<i32>(x));
        const u32 yI = static_cast<u32>(static_cast<i32>(y));
        return xI * xI + yI * yI;
    }

    [[gnu::noinline]] constexpr Vec2 normalize() const {
        constexpr int Frac = FPSize;
        static_assert(Frac <= 16, "FracPart > 16 overflows u32 during normalization");

        const i32 xRaw = x.raw();
        const i32 yRaw = y.raw();

        u32 ax = xRaw < 0 ? 0u - static_cast<u32>(xRaw) : static_cast<u32>(xRaw);
        u32 ay = yRaw < 0 ? 0u - static_cast<u32>(yRaw) : static_cast<u32>(yRaw);

        const u32 maxBits = ax | ay;
        if (maxBits == 0) {
            return {.x = FP(0), .y = FP(0)};
        }

        const int shift = __builtin_clz(maxBits) - 17;
        if (shift > 0) {
            ax <<= shift;
            ay <<= shift;
        } else if (shift < 0) {
            ax >>= -shift;
            ay >>= -shift;
        }

        const u32 lenSq = (ax * ax) + (ay * ay);
        const u32 len = fastISqrt(lenSq);

        const i32 xNorm = static_cast<i32>((ax << Frac) / len);
        const i32 yNorm = static_cast<i32>((ay << Frac) / len);

        return {
            .x = FP(xRaw < 0 ? -xNorm : xNorm),
            .y = FP(yRaw < 0 ? -yNorm : yNorm),
        };
    }
    FP length() const {
        return lengthSquared().sqrt();
    }

    u32 lengthInt() const {
        return fastISqrt(lengthSquaredInt());
    }
};


template <typename Storage>
struct IVec2 {
    Storage x, y;

    static constexpr  IVec2 fromInts(Storage x, Storage y) {
        return IVec2{.x = x, .y = y};
    }

    IVec2 operator+(const IVec2 other) const {
        return {.x = x + other.x, .y = y + other.y};
    }

    void operator+=(const IVec2 other) {
        x += other.x;
        y += other.y;
    }

    IVec2 operator-(const IVec2 other) const {
        return {.x = x - other.x, .y = y - other.y};
    }

    IVec2 operator-() const {
        return {.x = -x, .y = -y};
    }

    IVec2 operator*(const Storage other) const {
        return {.x = x * other, .y = y * other};
    }

    IVec2 operator/(const IVec2 other) const {
        return {.x = x / other.x, .y = y / other.y};
    }

    IVec2 operator/(const Storage other) const {
        return {.x = x / other, .y = y / other};
    }

    constexpr auto operator<=>(const IVec2& other) const = default;

    Storage dot(const IVec2& other) const {
        return x * other.x + y * other.y;
    }

    Storage cross(const IVec2& other) const {
        return x * other.y - y * other.x;
    }

    IVec2 abs() const {
        return {.x = std::abs(x), .y = std::abs(y)};
    }

    Storage lengthSquared() const {
        return x * x + y * y;
    }

    [[gnu::noinline]] IVec2 normalize() const {
        i32 xRaw = x.raw();
        i32 yRaw = y.raw();

        const u32 ax = std::abs(xRaw);
        const u32 ay = std::abs(yRaw);

        const u32 maxBits = ax | ay;

        if (maxBits == 0) {
            return {.x = 0, .y = 0};
        }

        int shift = __builtin_clz(maxBits) - 17;
        if (shift > 0) {
            xRaw <<= shift;
            yRaw <<= shift;
        } else if (shift < 0) {
            xRaw >>= -shift;
            yRaw >>= -shift;
        }

        const u32 lenSq = static_cast<u32>(xRaw * xRaw) +
                 static_cast<u32>(yRaw * yRaw);
        const u32 len = fastISqrt(lenSq);
        const i32 ilen = static_cast<i32>(len);
        const i32 xNorm = (xRaw << 12) / ilen;
        const i32 yNorm = (yRaw << 12) / ilen;

        return {.x = xNorm, .y = yNorm};
    }

    Storage length() const {
        return fastISqrt(lengthSquared());
    }

    bool isZero() const {
        return x == 0 && y == 0;
    }
};
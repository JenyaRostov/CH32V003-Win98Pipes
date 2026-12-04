#pragma once
#include "utils.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <compare>
/*#ifndef NDEBUG
constexpr bool kChecked = true;
#else
constexpr bool kChecked = false;
#endif*/
constexpr bool kChecked = false;

template <u8 FracPart, bool Checked = kChecked>
struct FixedPoint {
public:
    constexpr FixedPoint() = default;
    constexpr explicit FixedPoint(const i32 rawValue) {
        value = rawValue;
    }

    static FixedPoint fromRatio(const i32 num, const i32 den) {
        return FixedPoint((num << FracPart) / den);
    }

    [[ALWAYS_INLINE_ATTR]]
    constexpr static FixedPoint fromFloat(const float v) {
        return FixedPoint(static_cast<i32>(v * (1u << FracPart)));
    }

    [[ALWAYS_INLINE_ATTR]]
    constexpr static FixedPoint fromInt(const i32 v) {
        if constexpr (Checked) {
            constexpr i32 maxInt = (i32{1} << (31 - FracPart)) - 1;
            constexpr i32 minInt = -(i32{1} << (31 - FracPart));
            assert(v <= maxInt && "FixedPoint fromInt overflow");
            assert(v >= minInt && "FixedPoint fromInt underflow");
        }
        return FixedPoint((static_cast<u32>(v) << FracPart));
    }


    constexpr FixedPoint add(FixedPoint other) const {
        if constexpr (Checked) {
            const i64 result = static_cast<i64>(value) + static_cast<i64>(other.value);
            assert(result <= std::numeric_limits<i32>::max() && "FixedPoint add overflow");
            assert(result >= std::numeric_limits<i32>::min() && "FixedPoint add underflow");
        }
        return FixedPoint(value + other.value);
    }

    constexpr FixedPoint sub(FixedPoint other) const {
        if constexpr (Checked) {
            const i64 result = static_cast<i64>(value) - static_cast<i64>(other.value);
            assert(result <= std::numeric_limits<i32>::max() && "FixedPoint sub overflow");
            assert(result >= std::numeric_limits<i32>::min() && "FixedPoint sub underflow");
        }
        return FixedPoint(value - other.value);
    }

    [[gnu::noinline]] static constexpr i32 mul_raw_runtime(const i32 a, const i32 b) {
        return static_cast<i32>((static_cast<i64>(a) * static_cast<i64>(b)) >> FracPart);
    }

    constexpr FixedPoint mul(const FixedPoint other) const {
        if (std::is_constant_evaluated()) {
            return FixedPoint(static_cast<i32>((static_cast<i64>(value) * static_cast<i64>(other.value)) >> FracPart));
        }
        return FixedPoint(mul_raw_runtime(value, other.value));
    }

    /*[[gnu::noinline]] constexpr FixedPoint div(FixedPoint other) const {
        if constexpr (Checked) {
            assert(other.value != 0 && "FixedPoint div by zero");
        }
        if (other.value == 0) {
            return *this;
        }

        const i64 num = static_cast<i64>(value) << FracPart;
        const i64 res = num / other.value;

        if constexpr (Checked) {
            assert(res <= std::numeric_limits<i32>::max() && "FixedPoint div overflow");
            assert(res >= std::numeric_limits<i32>::min() && "FixedPoint div underflow");
        }
        return FixedPoint(static_cast<i32>(res));
    }*/
    [[gnu::noinline]] constexpr FixedPoint div(FixedPoint other) const {
        if (other.value == 0) {
            return *this;
        }

        const bool neg = (value < 0) ^ (other.value < 0);
        const u32 a = value < 0 ? -static_cast<u32>(value) : static_cast<u32>(value);
        const u32 b = other.value < 0 ? -static_cast<u32>(other.value) : static_cast<u32>(other.value);

        u32 rem = a >> (32 - FracPart);
        u32 quot = a << FracPart;

        for (u8 i = 0; i < 32; ++i) {
            rem = (rem << 1) | (quot >> 31);
            quot <<= 1;
            if (rem >= b) {
                rem -= b;
                quot |= 1;
            }
        }

        const i32 res = neg ? -static_cast<i32>(quot) : static_cast<i32>(quot);
        return FixedPoint(res);
    }

    constexpr FixedPoint operator+(const FixedPoint other) const {
        return this->add(other);
    }

    constexpr FixedPoint operator+(const i32 other) const {
        return *this + fromInt(other);
    }

    constexpr FixedPoint operator-(const FixedPoint other) const {
        return this->sub(other);
    }

    constexpr FixedPoint operator-(const i32 other) const {
        return *this - fromInt(other);
    }

    friend FixedPoint operator-(const i32 lhs, const FixedPoint& rhs) {
        return fromInt(lhs) - rhs;
    }

    friend FixedPoint operator+(const i32 lhs, const FixedPoint& rhs) {
        return fromInt(lhs) + rhs;
    }

    constexpr FixedPoint operator-() const {
        FixedPoint result = *this;
        result.value = -result.value;
        return result;
    }

    constexpr FixedPoint operator*(const FixedPoint other) const {
        return this->mul(other);
    }

    constexpr void operator*=(const FixedPoint other) {
        *this = this->mul(other);
    }

    constexpr FixedPoint operator/(const FixedPoint other) const {
        return this->div(other);
    }

    constexpr void operator/=(const FixedPoint other) {
        *this = this->div(other);
    }

    constexpr FixedPoint operator/(const u32 other) const {
        return *this / fromInt(other);
    }

    constexpr void operator+=(const FixedPoint other) {
        *this = *this + other;
    }

    constexpr void operator-=(const FixedPoint other) {
        *this = *this - other;
    }

    constexpr bool operator==(const FixedPoint& other) const = default;
    constexpr auto operator<=>(const FixedPoint& other) const = default;
    constexpr auto operator<=>(const int& other) const {
        return static_cast<i32>(*this) <=> other;
    }

    constexpr bool operator==(const int& other) const {
        return static_cast<i32>(*this) == other;
    }

    float toFloat() const {
        return static_cast<float>(value) / (1 << FracPart);
    }

    constexpr explicit operator i32() const {
        return value >> FracPart;
    }

    constexpr i32 raw() const {
        return value;
    }

    constexpr FixedPoint abs() const {
        return FixedPoint(value < 0 ? -value : value);
    }

    [[NO_INLINE_ATTR]]
    constexpr FixedPoint sqrt() const {
        if constexpr (Checked) {
            assert(static_cast<i32>(*this) < 1024);
        }
        static_assert(FracPart % 2 == 0, "FracSize must be even for exact bit-shift sqrt");
        static_assert(FracPart <= 22, "FracSize too large for < 1024 in 32-bit");

        if (raw() <= 0) return fromInt(0);

        constexpr int preShift = 22 - FracPart;
        const u32 val = static_cast<u32>(raw()) << preShift;
        const u32 root = fastISqrt(val);

        constexpr int postShift = FracPart - 11;

        if constexpr (postShift > 0) {
            return FixedPoint(root << postShift);
        } else if constexpr (postShift < 0) {
            return FixedPoint(root >> (-postShift));
        } else {
            return FixedPoint(root);
        }
    }

    constexpr static FixedPoint pi() {
        return fromFloat(3.141592f);
    }

    constexpr FixedPoint ceil() const {
        return FixedPoint((raw() + FRAC_MASK) & INT_MASK);
    }

    constexpr FixedPoint floor() const {
        return FixedPoint(raw() & INT_MASK);
    }
    i32 value;
private:
    constexpr static u32 FRAC_MASK = (1 << FracPart) - 1;
    constexpr static u32 INT_MASK = ~FRAC_MASK;
};

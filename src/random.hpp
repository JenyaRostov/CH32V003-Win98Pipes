#pragma once
#include "utils.hpp"
class Random {
public:
    static void setSeed(const u32 newSeed) {
        seed = newSeed;
    }

    static u32 next() {
        uint32_t z = (seed += 0x6D2B79F5UL);
        z = (z ^ (z >> 15)) * (z | 1UL);
        z ^= z + (z ^ (z >> 7)) * (z | 61UL);
        return z ^ (z >> 14);
    }

    template <double Probability>
    static bool chance() {
        static_assert(Probability >= 0.0 && Probability <= 1.0);
        constexpr uint32_t threshold = static_cast<uint32_t>(Probability * 4294967296.0);
        return next() < threshold;
    }

    //[0, N)
    [[NO_INLINE_ATTR]]
    static u32 index(const u32 N) {
        return ((next() >> 16) * N) >> 16;
    }
private:
    static inline u32 seed;
};
#pragma once

#include <chrono>
#include <concepts>
#include <ratio>
#include <tuple>
#include <type_traits>

#ifdef INSPECTION_BUILD
#define RELEASE_INLINE_ATTR gnu::noinline
#else
#define RELEASE_INLINE_ATTR gnu::always_inline
#endif

#define ALWAYS_INLINE_ATTR gnu::always_inline
#define NO_INLINE_ATTR gnu::noinline
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

struct Bit {
    using SentinelType = void;
    static constexpr u8 sizeInBits = 1;
    const u8 position;
    bool value;

    constexpr Bit(const u8 pos) : position(pos), value(false) {}

    constexpr Bit(const u8 pos, const bool val) : position(pos), value(val) {}
};

template <typename Sentinel>
struct BitProxy {
    using SentinelType = Sentinel;
    const u8 sizeInBits;
    const u8 position;
    const u32 value; // largest possible value
    constexpr BitProxy(const u8 size, const u8 pos, const u32 val) : sizeInBits(size), position(pos), value(val) {}
};
[[ALWAYS_INLINE_ATTR]]
inline static void compilerBarrier() {
    __asm volatile("" ::: "memory");
}

[[ALWAYS_INLINE_ATTR]]
inline static void nop() {
    __asm volatile("nop");
}

[[NO_INLINE_ATTR]]
static constexpr u32 fastISqrt(u32 n) {
    u32 root = 0, bit = 1UL << 30;
    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

using UReg_32_ptr = volatile u32*;
using UReg_16_ptr = volatile u16*;
#define TO_REG(addr) reinterpret_cast<UReg_32_ptr>(addr)
#define TO_REG_WITH_OFFSET(addr, offs, size) reinterpret_cast<UReg_##size##_ptr>(reinterpret_cast<u32>(addr) + offs)

template <typename T>
concept IsEnum = std::is_enum_v<T>;

template <IsEnum E>
constexpr bool hasFlag(E value, E flag) {
    using Underlying = std::underlying_type_t<E>;
    return (static_cast<Underlying>(value) & static_cast<Underlying>(flag)) != 0;
}

template <IsEnum... Enums>
constexpr auto combineFlags(Enums... values) {
    using EnumType = std::tuple_element_t<0, std::tuple<Enums...>>;
    auto val = (static_cast<std::underlying_type_t<Enums>>(values) | ...);
    return static_cast<EnumType>(val);
}

template <typename T>
concept IsValidBitStruct = requires {
    T::position;
    T::sizeInBits;
    T::value;

    requires std::same_as<std::remove_cvref_t<decltype(T::position)>, u8>;
    requires std::same_as<std::remove_cvref_t<decltype(T::sizeInBits)>, u8>;
    requires std::unsigned_integral<decltype(T::value)>;
};

template <typename T>
concept IsConstructibleValidBitStruct = requires {
    requires IsValidBitStruct<T>;
    requires std::is_constructible_v<T, const u8>;

    requires std::is_constructible_v<T, const u8, const bool>;
};

template <typename T>
concept ImplicitlyConvertibleToU8 = std::convertible_to<T, u8>;

template <typename T>
concept OnlyNumbers = std::is_arithmetic_v<T> && !std::is_enum_v<T>;

template <typename T>
constexpr T getBitMask(const T sizeInBits) {
    return (1U << sizeInBits) - 1U;
}

// TODO: bitIf<false> result passed directly to setBits variant might do << 255. Need to do something about that!
template <bool Guard>
constexpr Bit bitIf(const Bit bit) {
    if constexpr (Guard) {
        return bit;
    }
    return Bit{255, false};
}
template <auto Bit, bool Guard>
    requires(IsValidBitStruct<decltype(Bit)>)
constexpr auto bitIf() {
    if constexpr (Guard) {
        return BitProxy<typename decltype(Bit)::SentinelType>{Bit.sizeInBits, Bit.position, Bit.value};
    } else {
        return BitProxy<typename decltype(Bit)::SentinelType>{1, 255, 0};
    }
}

// Concats a pack of Bits into a tuple (to be later passed to setBits variants)
template <auto... Bits>
    requires(IsValidBitStruct<decltype(Bits)> && ...)
constexpr auto concatBits() {
    constexpr bool allSame = []() {
        if constexpr (sizeof...(Bits) == 0)
            return true;
        else
            return (std::is_same_v<std::tuple_element_t<0, std::tuple<decltype(Bits)...>>, decltype(Bits)> && ...);
    }();

    static_assert(allSame, "All passed bits must either come from the same register or be raw Bit{} instantiations.");

    using CommonType = std::common_type_t<decltype(Bits)...>;

    constexpr size_t N = sizeof...(Bits);
    constexpr std::array<CommonType, N> packed{Bits...};
    // Bit can have position 255 only when created from bitIf evaluated to false. We ignore these
    constexpr size_t matchCount = [&]() {
        size_t count = 0;
        for (const auto& bit : packed) {
            if (bit.position != 255) {
                count++;
            }
        }
        return count;
    }();

    constexpr auto indices = [&]() {
        std::array<size_t, N> idxs{};
        size_t writeIdx = 0;
        for (size_t i = 0; i < N; ++i) {
            if (packed[i].position != 255) {
                idxs[writeIdx++] = i;
            }
        }
        return idxs;
    }();

    return [&]<size_t... Is>(std::index_sequence<Is...>) {
        return std::make_tuple(packed[indices[Is]]...);
    }(std::make_index_sequence<matchCount>{});
}
template <typename T, auto... Bits>
    requires(std::unsigned_integral<T> && (IsValidBitStruct<decltype(Bits)> && ...))
[[RELEASE_INLINE_ATTR]]
inline static constexpr T collapseBits() {
    if constexpr (sizeof...(Bits) == 0) {
        return 0;
    }
    return ((static_cast<T>(Bits.value) << Bits.position) | ...);
}
template <typename T>
concept IsTupleLike = requires(T t) {
    typename std::tuple_size<std::remove_cvref_t<T>>::type;
    { std::get<0>(t) };
};

template <typename T, size_t... Is>
constexpr bool all_elements_satisfy(std::index_sequence<Is...>) {
    return (IsValidBitStruct<std::tuple_element_t<Is, std::remove_cvref_t<T>>> && ...);
}

template <typename T>
concept IsBitTuple = IsTupleLike<T> && []() {
    using PureT = std::remove_cvref_t<T>;
    constexpr size_t N = std::tuple_size_v<PureT>;
    return all_elements_satisfy<PureT>(std::make_index_sequence<N>{});
}();

template <typename Period = std::ratio<1>>
struct StructuralDuration {
    uint32_t ticks;

    template <typename Rep>
    constexpr StructuralDuration(const std::chrono::duration<Rep, Period> d) : ticks(d.count()) {}

    template <typename Rep, typename SourcePeriod>
    constexpr StructuralDuration(const std::chrono::duration<Rep, SourcePeriod> d) {
        auto converted = std::chrono::duration_cast<std::chrono::duration<u32, Period>>(d);
        ticks = converted.count();
    }
};

// same_as<void, typename Args::SentinelType> acts as an escape hatch when we want to pass raw Bit{}
// (for example when dealing with interrupt flags registers.)
#define SET_BITS_FUNC(className, addr)                                                                                              \
    template <IsValidBitStruct... Args>                                                                                             \
    [[RELEASE_INLINE_ATTR]]                                                                                                         \
    static inline void setBitsRMW(const Args... rest)                                                                               \
        requires((std::same_as<typename Args::SentinelType, ParentType> || std::same_as<void, typename Args::SentinelType>) && ...) \
    {                                                                                                                               \
        if constexpr (sizeof...(rest) == 0) {                                                                                       \
            return;                                                                                                                 \
        } else {                                                                                                                    \
            RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                                                \
            const StorageType mask = ((getBitMask<StorageType>(rest.sizeInBits) << rest.position) | ...);                           \
            const StorageType values = ((static_cast<StorageType>(rest.value) << rest.position) | ...);                             \
            *reg = (*reg & ~mask) | values;                                                                                         \
        }                                                                                                                           \
    }                                                                                                                               \
    template <IsBitTuple Tuple>                                                                                                     \
    [[RELEASE_INLINE_ATTR]]                                                                                                         \
    static inline void setBitsRMW(const Tuple tuple) {                                                                              \
        std::apply([](auto&&... args) { setBitsRMW(args...); }, tuple);                                                             \
    }

#define ADDRESSLESS_SET_BITS_FUNC(className)                                                                                        \
    template <IsValidBitStruct... Args>                                                                                             \
    [[RELEASE_INLINE_ATTR]]                                                                                                         \
    static inline void setBitsRMW(const Args... rest)                                                                               \
        requires((std::same_as<typename Args::SentinelType, ParentType> || std::same_as<void, typename Args::SentinelType>) && ...) \
    {                                                                                                                               \
        if constexpr (sizeof...(rest) == 0) {                                                                                       \
            return;                                                                                                                 \
        } else {                                                                                                                    \
            RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                                            \
            const StorageType mask = ((getBitMask<StorageType>(rest.sizeInBits) << rest.position) | ...);                           \
            const StorageType values = ((static_cast<StorageType>(rest.value) << rest.position) | ...);                             \
            *reg = (*reg & ~mask) | values;                                                                                         \
        }                                                                                                                           \
    }                                                                                                                               \
    template <IsBitTuple Tuple>                                                                                                     \
    [[RELEASE_INLINE_ATTR]]                                                                                                         \
    static inline void setBitsRMW(const Tuple tuple) {                                                                              \
        std::apply([](auto&&... args) { setBitsRMW(args...); }, tuple);                                                             \
    }

#define SET_BITS_FUNC_DIRECT(className, addr)                                                       \
    template <IsValidBitStruct... Args>                                                             \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitsDirect(const Args... rest) {                                          \
        if constexpr (sizeof...(rest) == 0) {                                                       \
            return;                                                                                 \
        }                                                                                           \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                    \
        const StorageType values = ((static_cast<StorageType>(rest.value) << rest.position) | ...); \
        *reg = values;                                                                              \
    }                                                                                               \
    template <IsValidBitStruct Bit>                                                                 \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitDirect() {                                                             \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                    \
        const StorageType values = ((static_cast<StorageType>(1) << Bit::position));                \
        *reg = values;                                                                              \
    }                                                                                               \
    template <u8 Bit>                                                                               \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitDirect() {                                                             \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                    \
        const StorageType values = ((static_cast<StorageType>(1) << Bit));                          \
        *reg = values;                                                                              \
    }

#define ADDRESSLESS_SET_BITS_FUNC_DIRECT(className)                                                 \
    template <IsValidBitStruct... Args>                                                             \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitsDirect(const Args... rest) {                                          \
        if constexpr (sizeof...(rest) == 0) {                                                       \
            return;                                                                                 \
        }                                                                                           \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                \
        const StorageType values = ((static_cast<StorageType>(rest.value) << rest.position) | ...); \
        *reg = values;                                                                              \
    }                                                                                               \
    template <IsValidBitStruct Bit>                                                                 \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitDirect() {                                                             \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                \
        const StorageType values = ((static_cast<StorageType>(1) << Bit::position));                \
        *reg = values;                                                                              \
    }                                                                                               \
    template <u8 Bit>                                                                               \
    [[RELEASE_INLINE_ATTR]]                                                                         \
    static inline void setBitDirect() {                                                             \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                \
        const StorageType values = ((static_cast<StorageType>(1) << Bit));                          \
        *reg = values;                                                                              \
    }

#define SET_BIT_MULTIBIT_REGISTER_FUNC(className, multibitBaseAddr)            \
    template <IsValidBitStruct Bit>                                            \
    [[RELEASE_INLINE_ATTR]]                                                    \
    static inline void setBitRMW(const Bit bit) {                              \
        UReg_32_ptr regBase = reinterpret_cast<UReg_32_ptr>(multibitBaseAddr); \
                                                                               \
        UReg_32_ptr reg = regBase + (bit.position >> 5u);                      \
        u32 mask = getBitMask(bit.sizeInBits) << (bit.position % 32);          \
        u32 values = (static_cast<u32>(bit.value) << (bit.position % 32));     \
        *reg = (*reg & ~mask) | values;                                        \
    }
#define SET_BIT_MULTIBIT_REGISTER_FUNC_DIRECT(className, multibitBaseAddr)     \
    template <IsValidBitStruct Bit>                                            \
    [[RELEASE_INLINE_ATTR]]                                                    \
    static inline void setBit(const Bit bit) {                                 \
        UReg_32_ptr regBase = reinterpret_cast<UReg_32_ptr>(multibitBaseAddr); \
                                                                               \
        UReg_32_ptr reg = regBase + (bit.position >> 5u);                      \
        u32 values = (static_cast<u32>(bit.value) << (bit.position % 32));     \
        *reg = values;                                                         \
    }                                                                          \
    template <IsValidBitStruct Bit>                                            \
    [[RELEASE_INLINE_ATTR]]                                                    \
    static constexpr inline void setBit() {                                    \
        UReg_32_ptr regBase = reinterpret_cast<UReg_32_ptr>(multibitBaseAddr); \
                                                                               \
        UReg_32_ptr reg = regBase + (Bit::position >> 5u);                     \
        u32 values = (1 << (Bit::position % 32));                              \
        *reg = values;                                                         \
    }

#define GET_BITS_FUNC(className, addr)                                                                \
    template <IsValidBitStruct... Args>                                                               \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBits(const Args... rest) {                                           \
                                                                                                      \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                      \
        const StorageType mask = ((getBitMask<StorageType>(rest.sizeInBits) << rest.position) | ...); \
        return *reg & mask;                                                                           \
    }                                                                                                 \
    template <IsValidBitStruct Bit>                                                                   \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBit() {                                                              \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                      \
        const StorageType mask = ((getBitMask<StorageType>(Bit::sizeInBits) << Bit::position));       \
        return (*reg & mask) >> Bit::position;                                                        \
    }                                                                                                 \
    template <u8 Bit>                                                                                 \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBit() {                                                              \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(addr));                      \
        const StorageType mask = ((getBitMask<StorageType>(1) << Bit));                               \
        return *reg & mask;                                                                           \
    }

#define SNAPSHOTTABLE_GET_BITS_FUNC()                                                                 \
    template <IsValidBitStruct... Args>                                                               \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    inline StorageType snapshotGetBits(const Args... rest) {                                          \
                                                                                                      \
        const StorageType mask = ((getBitMask<StorageType>(rest.sizeInBits) << rest.position) | ...); \
        return snapshotValue & mask;                                                                  \
    }                                                                                                 \
    template <IsValidBitStruct Bit>                                                                   \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    inline StorageType snapshotGetBit() {                                                             \
        const StorageType mask = ((getBitMask<StorageType>(Bit::sizeInBits) << Bit::position));       \
        return (snapshotValue & mask) >> Bit::position;                                               \
    }                                                                                                 \
    template <u8 Bit>                                                                                 \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    inline StorageType snapshotGetBit() {                                                             \
        const StorageType mask = ((getBitMask<StorageType>(1) << Bit));                               \
        return snapshotValue & mask;                                                                  \
    }

#define ADDRESSLESS_GET_BITS_FUNC(className)                                                          \
    template <IsValidBitStruct... Args>                                                               \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBits(const Args... rest) {                                           \
                                                                                                      \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                  \
        const StorageType mask = ((getBitMask<StorageType>(rest.sizeInBits) << rest.position) | ...); \
        return *reg & mask;                                                                           \
    }                                                                                                 \
    template <IsValidBitStruct Bit>                                                                   \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBit() {                                                              \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                  \
        const StorageType mask = ((getBitMask<StorageType>(Bit::sizeInBits) << Bit::position));       \
        return (*reg & mask) >> Bit::position;                                                        \
    }                                                                                                 \
    template <u8 Bit>                                                                                 \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                                             \
    static inline StorageType getBit() {                                                              \
        RegisterPointerType reg = (reinterpret_cast<RegisterPointerType>(BaseAddr));                  \
        const StorageType mask = ((getBitMask<StorageType>(1) << Bit));                               \
        return *reg & mask;                                                                           \
    }

#define GET_BIT_MULTIBIT_REGISTER_FUNC(className, multibitBaseAddr)            \
    template <IsValidBitStruct Bit>                                            \
    [[RELEASE_INLINE_ATTR]] [[nodiscard]]                                      \
    static inline u8 getBit() {                                                \
        UReg_32_ptr regBase = reinterpret_cast<UReg_32_ptr>(multibitBaseAddr); \
                                                                               \
        UReg_32_ptr reg = regBase + (Bit::position >> 5u);                     \
        u32 mask = getBitMask(Bit::sizeInBits) << (Bit::position % 32);        \
        return (*reg & mask) >> (Bit::position % 32);                          \
    }

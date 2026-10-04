#pragma once
#include "../../ch32fun/ch32fun/ch32fun.h"
#include "utils.hpp"

#define SIZE(size)               \
    using StorageType = u##size; \
    using RegisterPointerType = UReg_##regSize##_ptr;

#define DEFINE_METADATA(className, addr, regSize) \
    using ParentType = className;                 \
    SET_BITS_FUNC(className, addr, regSize)       \
    GET_BITS_FUNC(className, addr, regSize)

#define DEFINE_METADATA_DIRECT_WRITE(className, addr, regSize) \
    using ParentType = className;                              \
    SET_BITS_FUNC_DIRECT(className, addr, regSize)             \
    GET_BITS_FUNC(className, addr, regSize)

#define DEFINE_BIT(name, pos, type, _sizeInBits)      \
    struct name {                                     \
        using SentinelType = ParentType;              \
        static constexpr u8 position = pos;           \
        static constexpr u8 sizeInBits = _sizeInBits; \
        type value = {};                              \
        constexpr name() {}                           \
        constexpr name(type val) : value(val) {}      \
    };

#define DEFINE_SELF(addr, regSize)                                     \
    [[ALWAYS_INLINE_ATTR]] static inline UReg_##regSize##_ptr self() { \
        return (UReg_##regSize##_ptr)addr;                             \
    }                                                                  \
    [[ALWAYS_INLINE_ATTR]] static inline u##regSize value() { return *self(); }

// Assumes sequential register placement
#define DEFINE_MULTISLOT_REGISTER_METADATA(name, addr) \
    using ParentType = name;                           \
    SET_BIT_MULTIBIT_REGISTER_FUNC(name, addr)

#define DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(name, addr) \
    using ParentType = name;                                  \
    SET_BIT_MULTIBIT_REGISTER_FUNC_DIRECT(name, addr)         \
    GET_BIT_MULTIBIT_REGISTER_FUNC(name, addr)

struct CLOCK_CTRL {
    DEFINE_METADATA(CLOCK_CTRL, 0x40021000, 32)

    DEFINE_BIT(PLLEnabled, 24, u8, 1)
    DEFINE_BIT(PLLReady, 25, u8, 1)
};

struct CLOCK_CFG {
    DEFINE_METADATA(CLOCK_CFG, 0x40021004, 32)

    DEFINE_BIT(SystemClockSRC, 0, u8, 2)
    DEFINE_BIT(HBPrescaler, 4, u8, 4)
};

struct FLASH_ACTLR {
    DEFINE_METADATA(FLASH_ACTLR, 0x40022000, 32)

    DEFINE_BIT(LatencyState, 0, u8, 2)
};

struct SYSTICK_CTRL {
    DEFINE_METADATA(SYSTICK_CTRL, 0xE000F000, 32)

    DEFINE_BIT(Enabled, 0, u8, 1)
    DEFINE_BIT(DisablePrescaler, 2, u8, 1)
};

struct SYSTICK_COUNTER {
    DEFINE_SELF(0xE000F008, 32)
};

struct PB2_CLOCK_ENABLE {
    DEFINE_METADATA(PB2_CLOCK_ENABLE, 0x40021018, 32)

    DEFINE_BIT(PAEnable, 2, u8, 1)
    DEFINE_BIT(PCEnable, 4, u8, 1)
    DEFINE_BIT(PDEnable, 5, u8, 1)
    DEFINE_BIT(AFIOEnable, 0, u8, 1)
};

struct PB1_CLOCK_ENABLE {
    DEFINE_METADATA(PB1_CLOCK_ENABLE, 0x4002101C, 32)

    DEFINE_BIT(TIM2Enable, 0, u8, 1)
};

struct PB1_CLOCK_RESET {
    DEFINE_METADATA_DIRECT_WRITE(PB1_CLOCK_RESET, 0x40021010, 32)

    DEFINE_BIT(TIM2Reset, 0, u8, 1)
};

struct PB2_CLOCK_RESET {
    DEFINE_METADATA_DIRECT_WRITE(PB2_CLOCK_RESET, 0x4002100C, 32)

    DEFINE_BIT(AFIOReset, 0, u8, 1)
};
struct PFIC_IENR {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(PFIC_IENR, 0xE000E100)

    DEFINE_BIT(EXTI_ENABLE, 20, u8, 1)
    DEFINE_BIT(TIM2_ENABLE, 38, u8, 1)
};

struct PFIC_IRER {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(PFIC_IRER, 0xE000E180)

    DEFINE_BIT(EXTI_DISABLE, 20, u8, 1)
    DEFINE_BIT(TIM2_DISABLE, 38, u8, 1)
};

struct PFIC_ISR {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(PFIC_ISR, 0xE000E000)

    DEFINE_BIT(TIM2_ENABLE, 38, u8, 1)
};

struct PFIC_IPRR {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(PFIC_IPRR, 0xE000E280)

    DEFINE_BIT(TIM2_CLEAR, 38, u8, 1)
};
struct TIM2_CNT {
    DEFINE_SELF(0x40000024, 16)
};

struct TIM2_CTLR1 {
    DEFINE_METADATA(TIM2_CTLR1, 0x40000000, 16)

    DEFINE_BIT(CounterEnable, 0, u8, 1)
};

struct TIM2_PSC {
    DEFINE_SELF(0x40000028, 16)
};

struct TIM2_ATRLR {
    DEFINE_SELF(0x4000002C, 16)
};

struct TIM2_INTFR {
    DEFINE_METADATA_DIRECT_WRITE(TIM2_INTFR, 0x40000010, 16)
    DEFINE_SELF(0x40000010, 16)

    DEFINE_BIT(UIF, 0, u8, 1)
    DEFINE_BIT(CC1IF, 1, u8, 1)
};

struct TIM2_DMAINTENR {
    DEFINE_METADATA(TIM2_DMAINTENR, 0x4000000C, 16)

    DEFINE_BIT(UIE, 0, u8, 1)
    DEFINE_BIT(CC1IE, 1, u8, 1)
    DEFINE_BIT(CC2IE, 2, u8, 1)
    DEFINE_BIT(CC3IE, 3, u8, 1)
    DEFINE_BIT(CC4IE, 4, u8, 1)
};

struct TIM2_SWEVGR {
    DEFINE_METADATA_DIRECT_WRITE(TIM2_SWEVGR, 0x40000014, 16)

    DEFINE_BIT(UG, 0, u8, 1)
};

struct TIM2_CHCTLR1 {
    DEFINE_METADATA(TIM2_CHCTLR1, 0x40000018, 32)

    DEFINE_BIT(CC1S, 0, u8, 2)
    DEFINE_BIT(OC1PE, 3, u8, 1)
    DEFINE_BIT(OC1M, 4, u8, 3)

    DEFINE_BIT(CC2S, 8, u8, 2)
    DEFINE_BIT(OC2PE, 11, u8, 1)
    DEFINE_BIT(OC2M, 12, u8, 3)
};

struct TIM2_CHCTLR2 {
    DEFINE_METADATA(TIM2_CHCTLR1, 0x4000001C, 32)

    DEFINE_BIT(CC3S, 0, u8, 2)
    DEFINE_BIT(OC3PE, 3, u8, 1)
    DEFINE_BIT(OC3M, 4, u8, 3)

    DEFINE_BIT(CC4S, 8, u8, 2)
    DEFINE_BIT(OC4PE, 11, u8, 1)
    DEFINE_BIT(OC4M, 12, u8, 3)
};

struct TIM2_CHCVR {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(TIM2_CHCVR, 0x40000034)

    DEFINE_BIT(TIM2_CH1CVR, 0, u16, 16)
    DEFINE_BIT(TIM2_CH2CVR, 32, u16, 16)
    DEFINE_BIT(TIM2_CH3CVR, 64, u16, 16)
    DEFINE_BIT(TIM2_CH4CVR, 96, u16, 16)
};

struct TIM2_CCER {
    DEFINE_METADATA(TIM2_CCER, 0x40000020, 32)

    DEFINE_BIT(CC1E, 0, u8, 1)
    DEFINE_BIT(CC2E, 4, u8, 1)
    DEFINE_BIT(CC3E, 8, u8, 1)
    DEFINE_BIT(CC4E, 12, u8, 1)
};
struct AFIO_EXTICR {
    DEFINE_SELF(0x40010008, 32)
};

struct EXTI_INTENR {
    DEFINE_METADATA(EXTI_INTENR, 0x40010400, 32)
};

struct EXTI_FTENR {
    DEFINE_METADATA(EXTI_FTENR, 0x4001040C, 32)
};

struct EXTI_RTENR {
    DEFINE_METADATA(EXTI_RTENR, 0x40010408, 32)
};

struct EXTI_INTFR {
    DEFINE_METADATA_DIRECT_WRITE(EXTI_INTFR, 0x40010414, 32)
};

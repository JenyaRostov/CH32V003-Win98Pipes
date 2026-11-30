#pragma once
#include "../../ch32fun/ch32fun/ch32fun.h"
#include "utils.hpp"

#define SIZE(size)               \
    using StorageType = u##size; \
    using RegisterPointerType = UReg_##size##_ptr;

#define DEFINE_METADATA(className, addr) \
    using ParentType = className;        \
    SET_BITS_FUNC(className, addr)       \
    GET_BITS_FUNC(className, addr)

#define DEFINE_METADATA_DIRECT_WRITE(className, addr) \
    using ParentType = className;                     \
    SET_BITS_FUNC_DIRECT(className, addr)             \
    GET_BITS_FUNC(className, addr)

#define ADDRESSLESS_DEFINE_METADATA(className) \
    using ParentType = className;              \
    ADDRESSLESS_SET_BITS_FUNC(className)       \
    ADDRESSLESS_GET_BITS_FUNC(className)

#define ADDRESSLESS_DEFINE_METADATA_DIRECT_WRITE(className) \
    using ParentType = className;                           \
    ADDRESSLESS_SET_BITS_FUNC_DIRECT(className)             \
    ADDRESSLESS_GET_BITS_FUNC(className)

#define SNAPSHOTTABLE_DEFINE_METADATA(className) SNAPSHOTTABLE_GET_BITS_FUNC()

#define DEFINE_BIT(name, pos, type, _sizeInBits)      \
    struct name {                                     \
        using SentinelType = ParentType;              \
        static constexpr u8 position = pos;           \
        static constexpr u8 sizeInBits = _sizeInBits; \
        type value = {};                              \
        constexpr name() {}                           \
        constexpr name(type val) : value(val) {}      \
    };

#define DEFINE_ENUM_BACKING_CLASS(name) using EnumBackingType = name##Enums;

#define DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(name, pos, backingType, _sizeInBits, enumName)                   \
    struct name {                                                                               \
        using SentinelType = ParentType;                                                        \
        static constexpr u8 position = pos;                                                     \
        static constexpr u8 sizeInBits = _sizeInBits;                                           \
        backingType value = {};                                                                 \
        constexpr name() = delete;                                                              \
        constexpr name(EnumBackingType::enumName val) : value(static_cast<backingType>(val)) {} \
    };

#define DEFINE_ENUM_BACKED_BIT(name, pos, backingType, _sizeInBits, enumName)                   \
    struct name {                                                                               \
        using SentinelType = ParentType;                                                        \
        static constexpr u8 position = pos;                                                     \
        static constexpr u8 sizeInBits = _sizeInBits;                                           \
        backingType value = {};                                                                 \
        constexpr name() = delete;                                                              \
        constexpr name(enumName val) : value(static_cast<backingType>(val)) {} \
    };

#define DEFINE_SELF(addr)                                                                  \
    [[ALWAYS_INLINE_ATTR]] static inline RegisterPointerType self() {                      \
        return reinterpret_cast<RegisterPointerType>(addr);                                \
    }                                                                                      \
    [[ALWAYS_INLINE_ATTR]] static inline StorageType value() { return *self(); }           \
    [[ALWAYS_INLINE_ATTR]] static inline void setValue(StorageType val) { *self() = val; } \
    static constexpr u32 Addr = addr;

#define DEFINE_SNAPSHOTTABLE_SELF(regType, addr)                                               \
    DEFINE_SELF(addr)                                                                          \
    [[ALWAYS_INLINE_ATTR]] static inline ParentType snapshot() { return ParentType(value()); } \
                                                                                               \
private:                                                                                       \
    regType(StorageType value) : snapshotValue(value) {}                                       \
    StorageType snapshotValue;

#define ADDRESSLESS_DEFINE_SELF()                                     \
    [[ALWAYS_INLINE_ATTR]] static inline RegisterPointerType self() { \
        return reinterpret_cast<RegisterPointerType>(BaseAddr);       \
    }                                                                 \
    [[ALWAYS_INLINE_ATTR]] static inline StorageType value() { return *self(); }

// Assumes sequential register placement
#define DEFINE_MULTISLOT_REGISTER_METADATA(name, addr) \
    using ParentType = name;                           \
    SET_BIT_MULTIBIT_REGISTER_FUNC(name, addr)

#define DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(name, addr) \
    using ParentType = name;                                  \
    SET_BIT_MULTIBIT_REGISTER_FUNC_DIRECT(name, addr)         \
    GET_BIT_MULTIBIT_REGISTER_FUNC(name, addr)

#define UNPACK(...) __VA_ARGS__

#define ADDRESSLESS_REGISTER(name, definition, enums) \
    struct name##Enums {                              \
        UNPACK enums                                  \
    };                                                \
    template <u32 BaseAddr>                           \
    struct name definition

struct CLOCK_CTRL {
    SIZE(32)
    DEFINE_METADATA(CLOCK_CTRL, 0x40021000)

    DEFINE_BIT(PLLEnabled, 24, u8, 1)
    DEFINE_BIT(PLLReady, 25, u8, 1)
};

struct RCC_CFGR0 {
    enum class ADCPrescaler : u8 {
        Div2 = 0b000'00,
        Div4 = 0b010'00,
        Div6 = 0b100'00,
        Div8 = 0b110'00
    };
    SIZE(32)
    DEFINE_METADATA(RCC_CFGR0, 0x40021004)

    DEFINE_BIT(SystemClockSRC, 0, u8, 2)
    DEFINE_BIT(HBPrescaler, 4, u8, 4)
    DEFINE_ENUM_BACKED_BIT(ADCPRE, 11, u8, 5, ADCPrescaler)
};

struct FLASH_ACTLR {
    SIZE(32)
    DEFINE_METADATA(FLASH_ACTLR, 0x40022000)

    DEFINE_BIT(LatencyState, 0, u8, 2)
};

struct SYSTICK_CTRL {
    SIZE(32)
    DEFINE_METADATA(SYSTICK_CTRL, 0xE000F000)

    DEFINE_BIT(Enabled, 0, u8, 1)
    DEFINE_BIT(DisablePrescaler, 2, u8, 1)
};

struct SYSTICK_COUNTER {
    SIZE(32)
    DEFINE_SELF(0xE000F008)
};

struct PB1_CLOCK_ENABLE {
    SIZE(32)
    DEFINE_METADATA(PB1_CLOCK_ENABLE, 0x4002101C)

    DEFINE_BIT(TIM2Enable, 0, u8, 1)
};

struct PB2_CLOCK_ENABLE {
    SIZE(32)
    DEFINE_METADATA(PB2_CLOCK_ENABLE, 0x40021018)

    DEFINE_BIT(AFIOEnable, 0, u8, 1)
    DEFINE_BIT(PAEnable, 2, u8, 1)
    DEFINE_BIT(PCEnable, 4, u8, 1)
    DEFINE_BIT(PDEnable, 5, u8, 1)
    DEFINE_BIT(ADC1EN, 9, u8, 1)
    DEFINE_BIT(SPI1EN, 12, u8, 1)
    DEFINE_BIT(USART1Enabled, 14, u8, 1)
};

struct HB_CLOCK_ENABLE {
    SIZE(32)
    DEFINE_METADATA(HB_CLOCK_ENABLE, 0x40021014)
    DEFINE_BIT(DMAEnable, 0, u8, 1)
};
struct PB1_CLOCK_RESET {
    SIZE(32)
    DEFINE_METADATA_DIRECT_WRITE(PB1_CLOCK_RESET, 0x40021010)

    DEFINE_BIT(TIM2Reset, 0, u8, 1)
};

struct PB2_CLOCK_RESET {
    SIZE(32)
    DEFINE_METADATA_DIRECT_WRITE(PB2_CLOCK_RESET, 0x4002100C)

    DEFINE_BIT(AFIOReset, 0, u8, 1)
    DEFINE_BIT(ADC1RST, 9, u8, 1)
    DEFINE_BIT(SPI1RST, 12, u8, 1)
    DEFINE_BIT(USART1Reset, 14, u8, 1)
};

struct PFIC_IENR {
    DEFINE_MULTISLOT_REGISTER_METADATA_DIRECT(PFIC_IENR, 0xE000E100)

    DEFINE_BIT(EXTI_ENABLE, 20, u8, 1)
    DEFINE_BIT(DMA_CH1_ENABLE, 22, u8, 1)
    DEFINE_BIT(DMA_CH5_ENABLE, 26, u8, 1)
    DEFINE_BIT(USART_ENABLE, 32, u8, 1)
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
    SIZE(16)
    DEFINE_SELF(0x40000024)
};

struct TIM2_CTLR1 {
    SIZE(16)
    DEFINE_METADATA(TIM2_CTLR1, 0x40000000)

    DEFINE_BIT(CounterEnable, 0, u8, 1)
};

struct TIM2_PSC {
    SIZE(16)
    DEFINE_SELF(0x40000028)
};

struct TIM2_ATRLR {
    SIZE(16)
    DEFINE_SELF(0x4000002C)
};

struct TIM2_INTFR {
    SIZE(16)
    DEFINE_METADATA_DIRECT_WRITE(TIM2_INTFR, 0x40000010)
    DEFINE_SELF(0x40000010)

    DEFINE_BIT(UIF, 0, u8, 1)
    DEFINE_BIT(CC1IF, 1, u8, 1)
};

struct TIM2_DMAINTENR {
    SIZE(16)
    DEFINE_SELF(0x4000000C)
    DEFINE_METADATA(TIM2_DMAINTENR, 0x4000000C)

    DEFINE_BIT(UIE, 0, u8, 1)
    DEFINE_BIT(CC1IE, 1, u8, 1)
    DEFINE_BIT(CC2IE, 2, u8, 1)
    DEFINE_BIT(CC3IE, 3, u8, 1)
    DEFINE_BIT(CC4IE, 4, u8, 1)
};

struct TIM2_SWEVGR {
    SIZE(16)
    DEFINE_METADATA_DIRECT_WRITE(TIM2_SWEVGR, 0x40000014)

    DEFINE_BIT(UG, 0, u8, 1)
};

struct TIM2_CHCTLR1 {
    SIZE(16)
    DEFINE_SELF(0x40000018)
    DEFINE_METADATA(TIM2_CHCTLR1, 0x40000018)

    DEFINE_BIT(CC1S, 0, u8, 2)
    DEFINE_BIT(OC1PE, 3, u8, 1)
    DEFINE_BIT(OC1M, 4, u8, 3)

    DEFINE_BIT(CC2S, 8, u8, 2)
    DEFINE_BIT(OC2PE, 11, u8, 1)
    DEFINE_BIT(OC2M, 12, u8, 3)
};

struct TIM2_CHCTLR2 {
    SIZE(16)
    DEFINE_METADATA(TIM2_CHCTLR1, 0x4000001C)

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
    SIZE(16)
    DEFINE_METADATA(TIM2_CCER, 0x40000020)

    DEFINE_BIT(CC1E, 0, u8, 1)
    DEFINE_BIT(CC2E, 4, u8, 1)
    DEFINE_BIT(CC3E, 8, u8, 1)
    DEFINE_BIT(CC4E, 12, u8, 1)
};

struct AFIO_EXTICR {
    SIZE(32)
    DEFINE_SELF(0x40010008)
};

struct EXTI_INTENR {
    SIZE(32)
    DEFINE_METADATA(EXTI_INTENR, 0x40010400)
};

struct EXTI_FTENR {
    SIZE(32)
    DEFINE_METADATA(EXTI_FTENR, 0x4001040C)
};

struct EXTI_RTENR {
    SIZE(32)
    DEFINE_METADATA(EXTI_RTENR, 0x40010408)
};

struct EXTI_INTFR {
    SIZE(32)
    DEFINE_SELF(0x40010414)
    DEFINE_METADATA_DIRECT_WRITE(EXTI_INTFR, 0x40010414)
};

struct USART_STATR {
    SIZE(32)
    DEFINE_METADATA_DIRECT_WRITE(USART_STATR, 0x40013800)
    SNAPSHOTTABLE_DEFINE_METADATA(USART_STATR)
    DEFINE_BIT(IDLE, 4, u8, 1)
    DEFINE_BIT(TC, 6, u8, 1)  // transmission complete
    DEFINE_BIT(TXE, 7, u8, 1) // tx register empty
    DEFINE_SNAPSHOTTABLE_SELF(USART_STATR, 0x40013800)
};

struct USART_CTLR1 {
    SIZE(32)
    DEFINE_METADATA(USART_CTLR1, 0x4001380C)
    DEFINE_BIT(ReceiverEnable, 2, u8, 1)
    DEFINE_BIT(TransmitterEnable, 3, u8, 1)
    DEFINE_BIT(TXEmptyInterruptEnable, 7, u8, 1)
    DEFINE_BIT(USARTEnable, 13, u8, 1)
};

struct USART_CTLR2 {
    SIZE(32)
    DEFINE_METADATA(USART_CTLR2, 0x40013810)
};

struct USART_CTLR3 {
    SIZE(32)
    DEFINE_METADATA(USART_CTLR3, 0x40013814)
    DEFINE_BIT(DMARXEnable, 6, u8, 1)
    DEFINE_BIT(DMATXEnable, 7, u8, 1)
};

struct USART_BRR {
    SIZE(32)
    DEFINE_METADATA_DIRECT_WRITE(USART_BRR, 0x40013808)
    DEFINE_BIT(DIVFraction, 0, u8, 4)
    DEFINE_BIT(DIVMantissa, 4, u16, 12)
};

struct USART_DATAR {
    SIZE(32)
    DEFINE_SELF(0x40013804)
};

ADDRESSLESS_REGISTER(
    DMA_CFGR,
    {
        SIZE(32)
        DEFINE_ENUM_BACKING_CLASS(DMA_CFGR)
        ADDRESSLESS_DEFINE_METADATA(DMA_CFGR)
        DEFINE_BIT(Enable, 0, u8, 1)
        DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(TCIE, 1, u8, 1, TCIE)
        DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(DataTransferDirection, 4, u8, 1, DataTransferDirection)
        DEFINE_BIT(CyclicModeEnabled, 5, u8, 1)
        DEFINE_BIT(PeripheralAddressIncrementEnabled, 6, u8, 1)
        DEFINE_BIT(MemoryAddressIncrementEnabled, 7, u8, 1)
        DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(PeripheralAddressWidth, 8, u8, 2, PeripheralAddressWidth)
        DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(MemoryAddressWidth, 10, u8, 2, MemoryAddressWidth)
        DEFINE_ADDRESSLESS_ENUM_BACKED_BIT(ChannelPrioritySetting, 12, u8, 2, ChannelPriority)
    },
    (enum class DataTransferDirection : u8{FromPeripheral = 0, FromMemory = 1};
     enum class PeripheralAddressWidth : u8{Bits8 = 0b00, Bits16 = 0b01, Bits32 = 0b10};
     enum class MemoryAddressWidth : u8{Bits8 = 0b00, Bits16 = 0b01, Bits32 = 0b10};
     enum class ChannelPriority : u8{Low = 0b00, Medium = 0b01, High = 0b10, VeryHigh = 0b11};
     enum class InterruptsEnabled : u8{Disabled = 0, Enabled = 1};
     enum class TCIE : u8 {Disabled = 0, Enabled = 1};));

ADDRESSLESS_REGISTER(
    DMA_CNTR,
    {
        SIZE(32)
        ADDRESSLESS_DEFINE_SELF()
    },
    ());

ADDRESSLESS_REGISTER(
    DMA_PADDR,
    {
        SIZE(32)
        ADDRESSLESS_DEFINE_SELF()
    },
    ());

ADDRESSLESS_REGISTER(
    DMA_MADDR,
    {
        SIZE(32)
        ADDRESSLESS_DEFINE_SELF()
    },
    ());

struct DMA_INTFR {
    SIZE(32)
    DEFINE_SELF(0x40020000)
};
struct DMA_INTFCR {
    SIZE(32)
    DEFINE_SELF(0x40020004)
    DEFINE_METADATA_DIRECT_WRITE(DMA_INTFCR, 0x40020004)
};

struct SPI_CTRL1 {
    enum class BaudRate : u8 {
        HLCKDIV2,
        HLCKDIV4,
        HLCKDIV8,
        HLCKDIV16,
        HLCKDIV32,
        HLCKDIV64,
        HLCKDIV128,
        HLCKDIV256,
    };
    SIZE(16)
    DEFINE_METADATA(SPI_CTRL1, 0x40013000)
    DEFINE_BIT(MSTR, 2, u8, 1)
    DEFINE_ENUM_BACKED_BIT(BR, 3, u8, 3, BaudRate)
    DEFINE_BIT(SPE, 6, u8, 1)
    DEFINE_BIT(SSI, 8, u8, 1)
    DEFINE_BIT(SSM, 9, u8, 1)
};

struct SPI_CTRL2 {
    SIZE(16)
    DEFINE_METADATA(SPI_CTRL2, 0x40013004)
    DEFINE_BIT(RXDMAEN, 0, u8, 1)
    DEFINE_BIT(TXDMAEN, 1, u8, 1)
    DEFINE_BIT(SSOE, 2, u8, 1)
};

struct SPI_DATAR {
    SIZE(16)
    DEFINE_SELF(0x4001300C)
};

struct SPI_STATR {
    SIZE(16)
    DEFINE_METADATA(SPI_STATR, 0x40013008)
    DEFINE_BIT(RXNE, 0, u8, 1)
    DEFINE_BIT(TXE, 1, u8, 1)
    DEFINE_BIT(BSY, 7, u8, 1)
    DEFINE_SNAPSHOTTABLE_SELF(SPI_STATR, 0x40013008)
};

struct ADC1_CTLR2 {
    SIZE(32)
    enum class EXTSELVal : u8 {
        TRGOTim1,
        CC1Tim1,
        CC2Tim1,
        TRGOTim2,
        CC1Tim2,
        CC2Tim2,
        PD3PC2Events,
        SWSTART
    };
    DEFINE_METADATA(ADC1_CTLR2, 0x40012408)
    DEFINE_BIT(ADON, 0, u8, 1)
    DEFINE_BIT(CAL, 2, u8, 1)
    DEFINE_BIT(RSTCAL, 3, u8, 1)
    DEFINE_ENUM_BACKED_BIT(EXTSEL, 17, u8, 3, EXTSELVal)
    DEFINE_BIT(EXTTRIG, 20, u8, 1)
    DEFINE_BIT(SWSTART, 22, u8, 1)
};

struct ADC1_SAMPTR2 {
    enum class SampleTime : u8 {
        SampleTime3Cycles,
        SampleTime9Cycles,
        SampleTime15Cycles,
        SampleTime30Cycles,
        SampleTime43Cycles,
        SampleTime57Cycles,
        SampleTime73Cycles,
        SampleTime241Cycles,
    };
    SIZE(32)
    DEFINE_METADATA(ADC1_SAMPTR2, 0x40012410)
    DEFINE_ENUM_BACKED_BIT(SMP0, 0, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP1, 3, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP2, 6, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP3, 9, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP4, 12, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP5, 15, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP6, 18, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP7, 21, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP8, 24, u8, 3, SampleTime)
    DEFINE_ENUM_BACKED_BIT(SMP9, 27, u8, 3, SampleTime)
};

struct ADC1_RSQR1 {
    SIZE(32)
    DEFINE_METADATA(ADC1_RSQR1, 0x4001242C)
    DEFINE_BIT(SQ13, 0, u8, 5)
    DEFINE_BIT(SQ14, 5, u8, 5)
    DEFINE_BIT(SQ15, 10, u8, 5)
    DEFINE_BIT(SQ16, 15, u8, 5)
    DEFINE_BIT(L, 20, u8, 4)
};

struct ADC1_RSQR3 {
    SIZE(32)
    DEFINE_METADATA(ADC1_RSQR3, 0x40012434)
    DEFINE_BIT(SQ1, 0, u8, 5)
    DEFINE_BIT(SQ2, 5, u8, 5)
    DEFINE_BIT(SQ3, 10, u8, 5)
    DEFINE_BIT(SQ4, 15, u8, 5)
    DEFINE_BIT(SQ5, 20, u8, 5)
    DEFINE_BIT(SQ6, 25, u8, 5)
};

struct ADC1_STATR {
    SIZE(32)
    DEFINE_METADATA(ADC1_STATR, 0x40012400)
    DEFINE_BIT(EOC, 1, u8, 1)
};

struct ADC1_RDATAR {
    SIZE(32)
    DEFINE_SELF(0x4001244C)
};
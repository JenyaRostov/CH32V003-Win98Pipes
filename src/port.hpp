// ReSharper disable CppMemberFunctionMayBeStatic
#pragma once
#include "regs.hpp"
#include "interrupts.hpp"
#include "peripheral.hpp"
#include "pin.hpp"
#include "utils.hpp"
#include "register_flag.hpp"

#include <utility>

struct PinConfig {
    PinMode mode;
    PinCnf conf;
    bool inputPullUpOrOutputState;
    u8 index;

    [[nodiscard]]
    u32 getMask() const {
        return 0xF << (index * 4u);
    }

    [[nodiscard]]
    u32 getValues() const {
        return (static_cast<u8>(mode) | (static_cast<u8>(conf) << 2u)) << (index * 4u);
    }

    bool isOutput() const {
        return mode != PinMode::Input;
    }
    PinConfig(const PinMode mode, const PinCnf conf, const bool inputPullUpOrOutputState, Pin pin)
        : mode(mode), conf(conf), inputPullUpOrOutputState(inputPullUpOrOutputState), index(static_cast<u8>(pin) & 0b11111) {}
    PinConfig(const PinMode mode, const PinCnf conf, const bool inputPullUpOrOutputState, const u8 pin)
        : mode(mode), conf(conf), inputPullUpOrOutputState(inputPullUpOrOutputState), index(pin) {}
};

template <typename T>
concept IsPinConfig = std::is_same_v<std::decay_t<T>, PinConfig>;

class Port {
public:
    enum class ExternalInterruptTrigger { Rising, Falling, Both };

private:
    template <u32 BaseAddr, u8 PortIndex>
    class PortImpl {
        friend class Port;

    public:
        constexpr PortImpl() = default;

        template <IsPinConfig... Configs>
        [[RELEASE_INLINE_ATTR]]
        void setPinsConfig(const Configs... args) const {
            // Hardcoded to CH32V003 layout.
            // port config - offset 0
            // Not using the regs class here because its just convenient
            u32 value = *reinterpret_cast<UReg_32_ptr>(BaseAddr);
            const u32 mask = (static_cast<PinConfig>(args).getMask() | ...);
            const u32 values = (static_cast<PinConfig>(args).getValues() | ...);
            value = (value & ~mask) | values;
            *reinterpret_cast<UReg_32_ptr>(BaseAddr) = value;

            const auto reg = TO_REG_WITH_OFFSET(BaseAddr, 0x0C, 16);
            const auto inputPullUpMask =
                ((1 << static_cast<PinConfig>(args).index) |
                 ...);
            const auto inputPullUpValues = ((((static_cast<PinConfig>(args).inputPullUpOrOutputState) << static_cast<PinConfig>(args).index) ) |
                 ...);
            *reg = (*reg & ~inputPullUpMask) | inputPullUpValues;
        }

        // Both of these methods below work well with constexpr arguments. If
        // too many runtime arguments are required might update to something
        // else
        // Set pins to 1 atomically (BSHR)
        template <typename... Pins>
            requires((OnlyNumbers<Pins> && ...) || (std::same_as<Pins, Pin> && ...))
        [[RELEASE_INLINE_ATTR]]
        void setPinsAtomic(const Pins... args) const {
            const auto reg = TO_REG_WITH_OFFSET(BaseAddr, 0x10, 32);

            if constexpr ((std::same_as<Pins, Pin> && ...)) {
                *reg = ((1 << static_cast<u8>(Port::pinToIndex(args))) | ...);
            } else {
                *reg = ((1 << static_cast<u8>(args)) | ...);
            }
        }

        // Reset pins to 0 atomically (BCR)
        template <typename... Pins>
            requires((OnlyNumbers<Pins> && ...) || (std::same_as<Pins, Pin> && ...))
        [[RELEASE_INLINE_ATTR]]
        void resetPinsAtomic(const Pins... args) const {
            //same as above, but higher 16 bits of BSHR reg.
            const auto reg = TO_REG_WITH_OFFSET(BaseAddr, 0x14, 32);

            if constexpr ((std::same_as<Pins, Pin> && ...)) {
                *reg = ((1 << static_cast<u8>(Port::pinToIndex(args))) | ...);
            } else {
                *reg = ((1 << static_cast<u8>(args)) | ...);
            }
        }

        template <Pin Pin>
        [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
        u8 readPinValue() const {
            const auto reg = TO_REG_WITH_OFFSET(BaseAddr, 0x08, 32);
            return (*reg & (1 << pinToIndex(Pin))) != 0;
        }

    private:
        template <ImplicitlyConvertibleToU8... Pins>
        [[RELEASE_INLINE_ATTR]]
        void setPinsExternalInterruptPort(const Pins... args) const {
            UReg_32_ptr reg = AFIO_EXTICR::self();
            const u32 mask = ((0b11 << (static_cast<u8>(args) * 2)) | ...);
            const u8 portIndex = portIndexToEXTICRValue();
            const u32 value = ((portIndex << (static_cast<u8>(args) * 2)) | ...);
            *reg = (*reg & ~mask) | value;
        }

        static constexpr u8 portIndexToEXTICRValue() {
            if constexpr (PortIndex == 0) {
                return 0b00;
            } else if constexpr (PortIndex == 1) {
                return 0b10;
            } else {
                return 0b11;
            }
        }
    };

public:
    static constexpr PortImpl<0x40010800, 0> PA{};
    static constexpr PortImpl<0x40011000, 1> PC{};
    static constexpr PortImpl<0x40011400, 2> PD{};

    [[ALWAYS_INLINE_ATTR]]
    static void enableGPIO() {
#ifndef SIMULATOR
        PB2_CLOCK_ENABLE::setBitsRMW(PB2_CLOCK_ENABLE::PAEnable{true},
                                     PB2_CLOCK_ENABLE::PCEnable{true},
                                     PB2_CLOCK_ENABLE::PDEnable{true});
#endif
    }

    template <bool Enabled>
    [[ALWAYS_INLINE_ATTR]]
    static void enableAFIO() {
#ifndef SIMULATOR
        Peripheral<AFIOPeripheral>::enableClock<Enabled>();
#endif
    }

    template <Pin Pin, bool Enabled, ExternalInterruptTrigger Trigger>
    static constexpr void enableExternalPinInterrupt() {
        constexpr auto port = Port::fromPin<Pin>();
        constexpr u8 pinIndex = pinToIndex(Pin); // same as exti line index

        if constexpr (Enabled) {
            port.setPinsExternalInterruptPort(pinIndex);
            port.setPinsConfig(
                PinConfig(PinMode::Input, PinCnf::WithPullUpAndPullDownModeInput, false, Pin));

            if constexpr (Trigger == ExternalInterruptTrigger::Falling) {
                EXTI_FTENR::setBitsRMW(Bit(pinIndex, Enabled));
            } else if constexpr (Trigger == ExternalInterruptTrigger::Rising) {
                EXTI_RTENR::setBitsRMW(Bit(pinIndex, Enabled));
            } else {
                EXTI_FTENR::setBitsRMW(Bit(pinIndex, Enabled));
                EXTI_RTENR::setBitsRMW(Bit(pinIndex, Enabled));
            }
            // TODO: override interrupt C definition
        }
        EXTI_INTENR::setBitsRMW(Bit(pinIndex, Enabled));
        if constexpr (!Enabled) {
            Interrupts::clearFlagEXTI<Port::pinToIndex(Pin)>();
        }
    }

    template <Pin pin>
    static constexpr auto fromPin() {
        // upper 3 bits are the port index, rest are pin index
        const u32 portIndex = static_cast<u32>(pin) >> 5;

        if constexpr (portIndex == 0) {
            return PA;
        } else if constexpr (portIndex == 1) {
            return PC;
        } else {
            static_assert(portIndex == 2, "Invalid port index");
            return PD;
        }
    }

    static constexpr u8 pinToIndex(const Pin pin) { return static_cast<u8>(pin) & 0b11111; }

    static auto getEXTIInterruptFlag() {
        return RegisterFlag<EXTI_INTFR, u8, u32, RegisterClearOperation::W1C>{};
    }
};

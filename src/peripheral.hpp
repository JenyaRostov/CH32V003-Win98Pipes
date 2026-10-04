
#pragma once
#include "regs.hpp"

struct Tim2Peripheral {};
struct AFIOPeripheral {};

template <typename PeripheralTag>
struct PeripheralTraits;

template <>
struct PeripheralTraits<Tim2Peripheral> {
    using ResetRegister = PB1_CLOCK_RESET;
    using ResetBit = PB1_CLOCK_RESET::TIM2Reset;
    using ClockEnableRegister = PB1_CLOCK_ENABLE;
    using ClockEnableBit = PB1_CLOCK_ENABLE::TIM2Enable;
};

template <>
struct PeripheralTraits<AFIOPeripheral> {
    using ResetRegister = PB2_CLOCK_RESET;
    using ResetBit = PB2_CLOCK_RESET::AFIOReset;
    using ClockEnableRegister = PB2_CLOCK_ENABLE;
    using ClockEnableBit = PB2_CLOCK_ENABLE::AFIOEnable;
};
template <typename PeripheralTag>
class Peripheral {
private:
    using Traits = PeripheralTraits<PeripheralTag>;
    using ResetRegister = Traits::ResetRegister;
    using ResetBit = Traits::ResetBit;
    using ClockEnableRegister = Traits::ClockEnableRegister;
    using ClockEnableBit = Traits::ClockEnableBit;

public:
    static void reset() {
        ResetRegister::setBitsDirect(ResetBit{true});
        ResetRegister::setBitsDirect(ResetBit{false});
    }

    //Enables the clock for a peripheral in the clock tree
    template <bool Enabled>
    static void enableClock() {
        ClockEnableRegister::setBitsRMW(ClockEnableBit{Enabled});
    }
};

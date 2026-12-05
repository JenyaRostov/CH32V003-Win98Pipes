
#pragma once
#include "regs.hpp"

struct Tim2Peripheral {};
struct AFIOPeripheral {};
struct USART1Peripheral {};
struct DMAPeripheral {};
struct SPI1Peripheral {};
struct ADC1Peripheral {};
template <typename PeripheralTag>
struct PeripheralTraits;

template <typename T>
concept ResettablePeripheral = requires {
    typename PeripheralTraits<T>::ResetRegister;
    typename PeripheralTraits<T>::ResetBit;
};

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

template <>
struct PeripheralTraits<USART1Peripheral> {
    using ResetRegister = PB2_CLOCK_RESET;
    using ResetBit = PB2_CLOCK_RESET::USART1Reset;
    using ClockEnableRegister = PB2_CLOCK_ENABLE;
    using ClockEnableBit = PB2_CLOCK_ENABLE::USART1Enabled;
};

template <>
struct PeripheralTraits<DMAPeripheral> {
    using ClockEnableRegister = HB_CLOCK_ENABLE;
    using ClockEnableBit = HB_CLOCK_ENABLE::DMAEnable;
};

template <>
struct PeripheralTraits<SPI1Peripheral> {
    using ResetRegister = PB2_CLOCK_RESET;
    using ResetBit = PB2_CLOCK_RESET::SPI1RST;
    using ClockEnableRegister = PB2_CLOCK_ENABLE;
    using ClockEnableBit = PB2_CLOCK_ENABLE::SPI1EN;
};

template <>
struct PeripheralTraits<ADC1Peripheral> {
    using ResetRegister = PB2_CLOCK_RESET;
    using ResetBit = PB2_CLOCK_RESET::ADC1RST;
    using ClockEnableRegister = PB2_CLOCK_ENABLE;
    using ClockEnableBit = PB2_CLOCK_ENABLE::ADC1EN;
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

    // Enables the clock for a peripheral in the clock tree
    template <bool Enabled>
    static void enableClock() {
        ClockEnableRegister::setBitsRMW(ClockEnableBit{Enabled});
    }
};

// special cased since DMA does not have a reset register
template <>
class Peripheral<DMAPeripheral> {
private:
    using Traits = PeripheralTraits<DMAPeripheral>;
    using ClockEnableRegister = Traits::ClockEnableRegister;
    using ClockEnableBit = Traits::ClockEnableBit;

public:
    template <bool Enabled>
    static void enableClock() {
#ifndef SIMULATOR
        ClockEnableRegister::setBitsRMW(ClockEnableBit{Enabled});
#endif
    }
};

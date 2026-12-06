#pragma once
#include "dma.hpp"
#include "peripheral_config.hpp"
#define INTERRUPT extern "C" void __attribute__((interrupt, used))

// NOLINTBEGIN(misc-definitions-in-headers)
INTERRUPT TIM2_IRQHandler() {
    []<typename Cfg = PeripheralConfig>() {
        if constexpr (requires { Cfg::UART::onTimerInterrupt(); }) {
            Cfg::UART::onTimerInterrupt();
        }
    }();
}

INTERRUPT EXTI7_0_IRQHandler() {
    []<typename Cfg = PeripheralConfig>() {
        if constexpr (requires { Cfg::UART::onEXTIInterrupt(); }) {
            Cfg::UART::onEXTIInterrupt();
        }
    }();
}

INTERRUPT USART1_IRQHandler() {
    []<typename Cfg = PeripheralConfig>() {
        if constexpr (requires { Cfg::UART::onUSARTInterrupt(); }) {
            Cfg::UART::onUSARTInterrupt();
        }
    }();
}

INTERRUPT DMA1_Channel5_IRQHandler() { DMA<5>::onDMAInterrupt(); }

INTERRUPT DMA1_Channel3_IRQHandler() { DMA<3>::onDMAInterrupt(); }
// NOLINTEND(misc-definitions-in-headers)
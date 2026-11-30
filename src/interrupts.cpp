#include "hardwareUART.hpp"
#include "dma.hpp"
#include "pin.hpp"
//this file defines interrupt handlers
using UART = HardwareUART<Pin::PD_6, Pin::PD_5, 64, 460800>;
#define INTERRUPT extern "C" void __attribute__((interrupt, used))

INTERRUPT TIM2_IRQHandler() {
    UART::onTimerInterrupt();
}

INTERRUPT EXTI7_0_IRQHandler() {
    UART::onEXTIInterrupt();
}

INTERRUPT USART1_IRQHandler() {
    UART::onUSARTInterrupt();
}

INTERRUPT DMA1_Channel5_IRQHandler() {
    DMA<5>::onDMAInterrupt();
}

INTERRUPT DMA1_Channel3_IRQHandler() {
    DMA<3>::onDMAInterrupt();
}
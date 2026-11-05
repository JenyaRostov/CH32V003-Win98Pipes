
#include "hardwareUART.hpp"
#include "dma.hpp"
#include "pin.hpp"
//this file defines interrupt handlers
using UART = HardwareUART<Pin::PD_6, Pin::PD_5, 64, 460800>;

extern "C" {
void TIM2_IRQHandler();
void __attribute__((interrupt)) TIM2_IRQHandler() {
    UART::onTimerInterrupt();
}

void EXTI7_0_IRQHandler();
void __attribute__((interrupt)) EXTI7_0_IRQHandler() {
    UART::onEXTIInterrupt();
}
void USART1_IRQHandler();
void __attribute__((interrupt)) USART1_IRQHandler() {
    UART::onUSARTInterrupt();
}

void DMA1_Channel5_IRQHandler();
void __attribute__((interrupt)) DMA1_Channel5_IRQHandler() {
    DMA<5>::onDMAInterrupt();
}
}



#include "hardwareUART.hpp"
#include "dma.hpp"
#include "pin.hpp"
//this file defines interrupt handlers
using UART = HardwareUART<Pin::PD_6, Pin::PD_5, 64, 460800>;

extern "C" void __attribute__((interrupt)) TIM2_IRQHandler() {
    UART::onTimerInterrupt();
}


extern "C" void __attribute__((interrupt)) EXTI7_0_IRQHandler() {
    UART::onEXTIInterrupt();
}

extern "C" void __attribute__((interrupt)) USART1_IRQHandler() {
    UART::onUSARTInterrupt();
}

extern "C" void __attribute__((interrupt)) DMA1_Channel5_IRQHandler() {
    DMA<5>::onDMAInterrupt();
}

extern "C" void __attribute__((interrupt)) DMA1_Channel3_IRQHandler() {
    DMA<3>::onDMAInterrupt();
}






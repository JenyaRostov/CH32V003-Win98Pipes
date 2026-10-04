
extern "C" {
#include "ch32fun.h"
}
#include "clock.hpp"
#include "interrupts.hpp"
#include "softwareUART.hpp"
#include "utils.hpp"
#include <limits>
#include <stdio.h>
// use defines to make more meaningful names for our GPIO pins
#define PIN_1 PD0
#define PIN_K PD4
#define PIN_BOB PD6
#define PIN_KEVIN PC0

using UART = SoftwareUART<Pin::PD_6, Pin::PD_5, 64, 9600>;

static inline bool enabled = true;
extern "C" {
void TIM2_IRQHandler();
void __attribute__((interrupt)) TIM2_IRQHandler() {
    //UART::onTimerInterrupt();
    //TIM2_INTFR::setBitsDirect(TIM2_INTFR::UIF{0});
    // TODO: ^ RETURN THAT
    if (Clock::Timer2::checkAndClearFlag<Clock::Timer2::InterruptFlag::CC1>()) {
        enabled = !enabled;
        if (enabled) {
            Port::PC.setPinsAtomic(3);
        } else {
            Port::PC.resetPinsAtomic(3);
        }
        //printf("%d\n", TIM2_CNT::value());
    }
}

void EXTI7_0_IRQHandler();
void __attribute__((interrupt)) EXTI7_0_IRQHandler() {
    Interrupts::clearFlagEXTI<4>();

    Port::PC.enableExternalPinInterrupt<Pin::PC_4, false, Port::ExternalInterruptTrigger::Falling>();
    printf("Test");
}
}

int main() {
    // SetupDebugPrintf
    *DMDATA1 = 0x00;
    *DMDATA0 = 0x80;
    /* 	SystemInit();

            funGpioInitAll(); // Enable GPIOs

            funPinMode( PIN_1,     GPIO_Speed_10MHz | GPIO_CNF_OUT_PP ); // Set
       PIN_1 to output funPinMode( PIN_K,     GPIO_Speed_10MHz | GPIO_CNF_OUT_PP
       ); // Set PIN_K to output funPinMode( PIN_BOB,   GPIO_Speed_10MHz |
       GPIO_CNF_OUT_PP ); // Set PIN_BOB to output funPinMode( PIN_KEVIN,
       GPIO_Speed_10MHz | GPIO_CNF_OUT_PP ); // Set PIN_KEVIN to output

            while(1)
            {
                    funDigitalWrite( PIN_1,     FUN_HIGH ); // Turn on PIN_1
                    funDigitalWrite( PIN_K,     FUN_HIGH ); // Turn on PIN_K
                    funDigitalWrite( PIN_BOB,   FUN_HIGH ); // Turn on PIN_BOB
                    funDigitalWrite( PIN_KEVIN, FUN_HIGH ); // Turn on PIN_KEVIN
                    Delay_Ms( 250 );
                    funDigitalWrite( PIN_1,     FUN_LOW );  // Turn off PIN_1
                    funDigitalWrite( PIN_K,     FUN_LOW );  // Turn off PIN_K
                    funDigitalWrite( PIN_BOB,   FUN_LOW );  // Turn off PIN_BOB
                    funDigitalWrite( PIN_KEVIN, FUN_LOW );  // Turn off
       PIN_KEVIN Delay_Ms( 250 );
            } */
    Clock::setupHighSpeed();
    Port::enableGPIO();
    Port::enableAFIO<true>();
    Interrupts::enableEXTI<true>();

    Port::PC.setPinsConfig(
        PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, 0));

    // volatile u32* pcConf = (volatile u32*)0x40011000;
    //*pcConf = 0x44444441; //CNF0 to push-pull[2-3], MODE0 to output [0-1]
    volatile u32 *pcSetReset = (volatile u32 *)0x40011010;
    volatile u32 *pcReset = (volatile u32 *)0x40011014;
    *pcSetReset = 1;
    //*pcSetReset = 0b1; //set port 0 to high
    int counter = 0;
    Clock::enableSystickCounter(true, false);
    UART::setup();
    Port::PC.setPinsConfig(
        PinConfig(PinMode::Output10MHz, PinCnf::UniversalPushPullOutput, 3));

    // UART::sendByte(0);

    __enable_irq();
    // printf("Hello world!");


    // TODO: TEST BLOCK
    Clock::Timer2::enable<true>(
        []() { Clock::Timer2::configureAsCompareTimer<
            combineFlags(Clock::Timer2::ChannelFlag::CC1)>(1); });
    Clock::Timer2::enableCompareChannelInterrupts<Clock::Timer2::ChannelFlag::CC1, true>();
    Clock::Timer2::setChannelCompareValue<Clock::Timer2::ChannelFlag::CC1>(25000);
    //TODO: TEST BLOCK ^
    Port::PC.enableExternalPinInterrupt<Pin::PC_4, true, Port::ExternalInterruptTrigger::Falling>();
    while (1) {

        /*UART::sendByteNonBlocking('a');
        UART::sendByteNonBlocking('b');
        UART::sendByteNonBlocking('c');
        auto bit2 = Interrupts::isInterruptEnabled<PFIC_ISR::TIM2_ENABLE>();
        Clock::sleepBusyMs(500);
        auto bit = Interrupts::isInterruptEnabled<PFIC_ISR::TIM2_ENABLE>();
        UART::sendByteNonBlocking(bit ? 'O' : 'N');
        UART::sendByteNonBlocking(bit2 ? 'O' : 'N');
        UART::sendByteNonBlocking('\r');
        UART::sendByteNonBlocking('\n');*/

        // UART::sendString("Hello world!");
        __asm__ volatile("nop"); // Forces GCC to keep the loop intact
        if (TIM2_CNT::value() > 498) {
        }
    }
}

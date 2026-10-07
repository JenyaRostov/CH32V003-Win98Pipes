
extern "C" {
#include "ch32fun.h"
}
#include "clock.hpp"
#include "hardwareUART.hpp"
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
static inline bool enabled2 = true;
extern "C" {
void TIM2_IRQHandler();
void __attribute__((interrupt)) TIM2_IRQHandler() {
    UART::onTimerInterrupt();
    // TIM2_INTFR::setBitsDirect(TIM2_INTFR::UIF{0});
    //  TODO: ^ RETURN THAT
    /*using Timer2 = Clock::Timer2;
    auto flag = Timer2::getInterruptFlag();
    if (flag.checkAndClear<Timer2::InterruptFlag::CC1IF>() &&
        Timer2::isCompareChannelEnabled<Timer2::ChannelFlag::CC1>()) {
        enabled = !enabled;
        if (enabled) {
            Port::PC.setPinsAtomic(3);
        } else {
            Port::PC.resetPinsAtomic(3);
        }
        // printf("%d\n", TIM2_CNT::value());
    }
    if (flag.checkAndClear<Timer2::InterruptFlag::CC2IF>() &&
        Timer2::isCompareChannelEnabled<Timer2::ChannelFlag::CC2>()) {
        enabled2 = !enabled2;
        if (enabled2) {
            Port::PC.setPinsAtomic(4);
        } else {
            Port::PC.resetPinsAtomic(4);
        }
    }*/
}

void EXTI7_0_IRQHandler();
void __attribute__((interrupt)) EXTI7_0_IRQHandler() {
    UART::onEXTIInterrupt();

    //Port::PC.enableExternalPinInterrupt<Pin::PC_4, false, Port::ExternalInterruptTrigger::Falling>();

}
}

static inline std::array<u32, 128> numbersHistory;
static inline std::array<u32, 128> numbersHistory2;
static inline size_t numbersHistoryIndex = 0;
static inline size_t numbersHistory2Index = 0;
static inline u32 sleepCount{0};
static inline bool started{false};
[[noreturn]]
static void UARTCalculatorRoutine() {
    printf("Starting calc \n");
    //busy wait here since we don't have other "work" to do
    while (true) {
        while (UART::bytesAvailableToRead() < 8) {
            UART::sleepForByteWindow();
            sleepCount++;
            if (sleepCount >= 1000 && started) {
                __disable_irq();
                printf("Last numbers: \n");
                for (int i = 0; i < numbersHistory.size(); i += 2) {
                    if (i + 1 >= numbersHistory.size()) {
                        break;
                    }
                    printf("%u[%x] %u[%x] %u\n", numbersHistory[i], numbersHistory[i], numbersHistory[i+1], numbersHistory[i+1], numbersHistory2[i >> 1]);
                }
                /*printf("Last bits: \n");
                for (int i = 0; i < 512 / 32; i++) {
                    printf("0b");
                    for (int j = 0; j < 32; j++) {
                        printf("%u", UART::rxBitHistory[j + i * 32]);
                    }
                    printf("\n");
                }*/
                NVIC_SystemReset();
            }
        }
        started = true;
        sleepCount = 0;
        //UART::sendString("Received two numbers\n\r");
        const u32 first = UART::read<u32>();
        const u32 second = UART::read<u32>();
        if (first == 0xFFFFFFFF || second == 0xFFFFFFFF) {

        }
        numbersHistory[numbersHistoryIndex++ & 127] = first;
        numbersHistory[numbersHistoryIndex++ & 127] = second;
        numbersHistory2[(numbersHistory2Index++ & 127)] = first + second;
        //char buffer[32];
        //mini_snprintf(buffer, sizeof(buffer), "%u\n\r", first + second);
        //UART::send(first + second);
        //printf("%u\n", UART::bytesAvailableToRead());
        UART::send(first + second);
        //UART::send(second);
        //UART::sendByte(0);
        //UART::send(static_cast<u32>(5));
        //printf("%u %u\n", first, second);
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
        PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, 0));

    int counter = 0;
    Clock::enableSystickCounter(true, false);
    UART::setup();
    Port::PC.setPinsConfig(
        PinConfig(PinMode::Output10MHz, PinCnf::UniversalPushPullOutput, false, 3));
    Port::PC.setPinsConfig(
       PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, 4));

    Port::PC.setPinsAtomic(4);

    // UART::sendByte(0);

    __enable_irq();
    // printf("Hello world!");


    // TODO: TEST BLOCK

    //UART::sendString("Enabled \n\r");
    UARTCalculatorRoutine();
    //TODO: TEST BLOCK ^
    while (1) {

        //UART::sendString("Hello world!\n\r");
        Clock::sleepBusyMs(500);
        printf("Bytes available %d\n", UART::bytesAvailableToRead());
        //UART::sendString("Hello world!");
        __asm__ volatile("nop"); // Forces GCC to keep the loop intact
        if (TIM2_CNT::value() > 498) {
        }
    }
}

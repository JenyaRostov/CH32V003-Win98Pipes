
#include "random.hpp"
extern "C" {
#include "ch32fun.h"
}
#include "clock.hpp"
#include "hardwareUART.hpp"

#include "interrupts.hpp"
#include "peripheral_config.hpp"
#include "softwareUART.hpp"
#include "software_spi.hpp"
#include "st7735s.hpp"
#include "utils.hpp"
#include "screensaver_config.hpp"
#include "interrupts.cpp"

#include <limits>
#include <stdio.h>

// use defines to make more meaningful names for our GPIO pins
#define PIN_1 PD0
#define PIN_K PD4
#define PIN_BOB PD6
#define PIN_KEVIN PC0


void enableADCPC4() {
    Port::PC.setPinsConfig(PinConfig(PinMode::Input, PinCnf::AnalogInput, false, Pin::PC_4));

    RCC_CFGR0::setBitsRMW(RCC_CFGR0::ADCPRE{RCC_CFGR0::ADCPrescaler::Div8});
    Peripheral<ADC1Peripheral>::enableClock<true>();
    Peripheral<ADC1Peripheral>::reset();
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::ADON{1});
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::RSTCAL{1});
    while (ADC1_CTLR2::getBit<ADC1_CTLR2::RSTCAL>()){}
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::CAL{1});
    while (ADC1_CTLR2::getBit<ADC1_CTLR2::CAL>()){}

    ADC1_SAMPTR2::setBitsRMW(ADC1_SAMPTR2::SMP2{ADC1_SAMPTR2::SampleTime::SampleTime241Cycles});
    ADC1_RSQR1::setBitsRMW(ADC1_RSQR1::L{0});
    ADC1_RSQR3::setBitsRMW(ADC1_RSQR3::SQ1{2});
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::EXTTRIG{1},
        ADC1_CTLR2::EXTSEL{ADC1_CTLR2::EXTSELVal::SWSTART});
}
void setRandomSeedFromADC() {
    const auto readADC = [&]() {
        ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::SWSTART{1});
        while (!(ADC1_STATR::getBit<ADC1_STATR::EOC>())){}

        return static_cast<uint16_t>(ADC1_RDATAR::value());
    };

    u32 seed = 0;
    for (int i = 0; i < 32; i++) {
        seed = (seed ^ (readADC() & 0b111u)) + Random::next();
    }
    Random::setSeed(seed);
}
extern "C" [[noreturn, gnu::used]] void __assert_func(const char* file, int line, const char* func, const char* expr) {
    __disable_irq();
    Peripheral<DMAPeripheral>::enableClock<false>();
    char lineStr[12];
    mini_snprintf(lineStr, sizeof(lineStr), "%d", line);
    UART::sendStringsBlocking("ASSERTION FAILED: ", expr, " (", file, ":", lineStr, " in ", func, ")\r\n");
    UART::waitForTC();
    while (1) {
        asm volatile("ebreak");
    }
}

int main() {

    // SetupDebugPrintf
    *DMDATA1 = 0x00;
    *DMDATA0 = 0x80;

    Clock::setupHighSpeed();
    Port::enableGPIO();
    Port::enableAFIO<true>();
    Interrupts::enableEXTI<true>();
    Peripheral<DMAPeripheral>::enableClock<true>();

    Clock::enableSystickCounter(true, false);
    //UART::setup();


    // UART::sendByte(0);

    __enable_irq();
    // printf("Hello world!");


    SPI::setup();

    Port::PC.setPinsConfig(
        PinConfig(PinMode::Output2Mhz, PinCnf::UniversalPushPullOutput, false, Pin::PC_2),
        PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, Pin::PC_7));

    ST7735::setup();

    //TODO: ALlow the user to define RST pin that will listen to a button press for example and reset everything. also reset everything
    // once all the pipes are terminated.
    using Pipes = ScreensaverT;
    Pipes::setPipeCoords(0, 0,0,0);
    //drawColors();
    //TODO: PC7 is A0 (data select, HIGH if data, LOW if command)
    //TODO: PC2 is RST
    while (true) {
        //printf("Test %u\n", USART_STATR::getBit<USART_STATR::IDLE>());
        Clock::sleepBusyMs(500);
        //UART::sendString("Hello world!\n\r");
    }

}

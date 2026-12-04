#include "random.hpp"
#ifndef SIMULATOR
extern "C" {
#include "ch32fun.h"
}
#include "hardwareUART.hpp"
#include "interrupts.inl"
#include "peripheral_config.hpp"
#include "st7735s.hpp"
#include "utils.hpp"
#endif
#include "clock.hpp"
#include "screensaver_config.hpp"

#include <limits>
#include <stdio.h>

// use defines to make more meaningful names for our GPIO pins
#define PIN_1 PD0
#define PIN_K PD4
#define PIN_BOB PD6
#define PIN_KEVIN PC0

#ifndef SIMULATOR
extern "C" {
uintptr_t __stack_chk_guard = 0xDEADBEEF;
[[noreturn, gnu::used]] void __stack_chk_fail(void) {
    uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    printf("D%d", caller);
    while (1) {}
}
}
extern "C" [[noreturn, gnu::used]] void __ubsan_handle_out_of_bounds(void* data, unsigned long index) {
    printf("T%d", index);
    while (1){nop();}
}
#endif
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
#ifndef SIMULATOR
/*extern "C" [[noreturn, gnu::used]] void __assert_func(const char* file, int line, const char* func, const char* expr) {
    __disable_irq();
    Peripheral<DMAPeripheral>::enableClock<false>();
    if constexpr (requires {PeripheralConfig::UART::sendByte();}) {
        char lineStr[12];
        mini_snprintf(lineStr, sizeof(lineStr), "%d", line);
        PeripheralConfig::UART::sendStringsBlocking("ASSERTION FAILED: ", expr, " (", file, ":", lineStr, " in ", func, ")\r\n");
        PeripheralConfig::UART::waitForTC();
    }
    while (1) {
        asm volatile("ebreak");
    }
}*/
#endif
template <u32 TargetFPS>
static void fpsLimit(const u32 startTicks) {
    const u32 nowTicks = Clock::getCounterValue();
    constexpr u32 usPerFrame = 1'000'000u / TargetFPS;
    const u32 ticksPerFrame = usPerFrame * Clock::getTicksPerUs();
    const u32 frameTook = nowTicks - startTicks;
    if (frameTook < ticksPerFrame) {
        Clock::sleepBusyTicks(ticksPerFrame - frameTook);
    }
}
#ifndef SIMULATOR
extern uint32_t _ebss;
static void initStackGuard() {
    uint32_t* p = &_ebss;
    uint32_t* sp;
    asm volatile("mv %0, sp" : "=r"(sp));
    // Leave a 16-byte safety margin below current SP
    while (p < sp - 4) {
        *p++ = 0xDEADBEEF;
    }
}

void checkStackGuard() {
    // Check the bottom 32 bytes right above _ebss
    uint32_t* guard = &_ebss;
    for (int i = 0; i < 8; ++i) {
        if (guard[i] != 0xDEADBEEF) {
            printf("T");
            while (1) {}
        }
    }
}
#endif
int main() {



#ifndef SIMULATOR
    initStackGuard();
    // SetupDebugPrintf
    *DMDATA1 = 0x00;
    *DMDATA0 = 0x80;
#endif
    Clock::setupHighSpeed();
    Port::enableGPIO();
    Port::enableAFIO<true>();
    Peripheral<DMAPeripheral>::enableClock<true>();

    Clock::enableSystickCounter(true, false);
    //UART::setup();

#ifndef SIMULATOR
    //__enable_irq();
    PeripheralConfig::SPI::setup();
    Port::PC.setPinsConfig(
        PinConfig(PinMode::Output2Mhz, PinCnf::UniversalPushPullOutput, false, Pin::PC_2),
        PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, Pin::PC_7));

    PeripheralConfig::ST7735::setup();
#endif
    //TODO: ALlow the user to define RST pin that will listen to a button press for example and reset everything. also reset everything
    // once all the pipes are terminated.
    using Pipes = ScreensaverT;
    Pipes::setFlushFunction([](const u8* tile, const u32 left, const u32 right, const u32 top, const u32 bottom, const u32 width, const u32 height, u32 area) {
        /*u16 line[Pipes::kTileWidth];
        ST7735::beginStream(left, top, right - 1, bottom - 1);
        for (u32 y = 0; y < height; y++) {
            for (u32 x = 0; x < width; ++x) {
                line[x] = Pipes::getPixelColorFromTileColor(tile[y * width + x]);
            }
            ST7735::writeStream(line, width);
        }
        ST7735::endStream();*/
    });
    Pipes::setPipeCoords(0, 3,3,0);
    while (true) {
        const u32 frameStart = Clock::getCounterValue();
        Pipes::step();
#ifndef SIMULATOR
        checkStackGuard();
#endif
        fpsLimit<60>(frameStart);
    }
    /*while (true) {
        Pipes::step();
    }*/

}

#ifndef SIMULATOR
extern "C" {
#include "ch32fun.h"
}
#include "hardware_uart.hpp"
#include "interrupts.inl"
#include "peripheral_config.hpp"
#include "st7735s.hpp"
#include "utils.hpp"
#endif
#include "clock.hpp"
#include "random.hpp"
#include "screensaver_config.hpp"

#include <stdio.h>

static void enableADCPC4() {
    Port::PC.setPinsConfig(PinConfig(PinMode::Input, PinCnf::AnalogInput, false, Pin::PC_4));

    RCC_CFGR0::setBitsRMW(RCC_CFGR0::ADCPRE{RCC_CFGR0::ADCPrescaler::Div8});
    Peripheral<ADC1Peripheral>::enableClock<true>();
    Peripheral<ADC1Peripheral>::reset();
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::ADON{1});
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::RSTCAL{1});
    while (ADC1_CTLR2::getBit<ADC1_CTLR2::RSTCAL>()) {
    }
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::CAL{1});
    while (ADC1_CTLR2::getBit<ADC1_CTLR2::CAL>()) {
    }

    ADC1_SAMPTR2::setBitsRMW(ADC1_SAMPTR2::SMP2{ADC1_SAMPTR2::SampleTime::SampleTime241Cycles});
    ADC1_RSQR1::setBitsRMW(ADC1_RSQR1::L{0});
    ADC1_RSQR3::setBitsRMW(ADC1_RSQR3::SQ1{2});
    ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::EXTTRIG{1}, ADC1_CTLR2::EXTSEL{ADC1_CTLR2::EXTSELVal::SWSTART});
}
[[NO_INLINE_ATTR]]
static void setRandomSeedFromADC() {
    const auto readADC = [&]() {
        ADC1_CTLR2::setBitsRMW(ADC1_CTLR2::SWSTART{1});
        while (!(ADC1_STATR::getBit<ADC1_STATR::EOC>())) {
        }

        return static_cast<uint16_t>(ADC1_RDATAR::value());
    };

    u32 seed = 0;
    for (int i = 0; i < 32; i++) {
        seed = (seed ^ (readADC() & 0b111u)) + Random::next();
    }
    Random::setSeed(seed);
}
#ifndef SIMULATOR
extern "C" [[noreturn, gnu::used]] void __assert_func(const char* file, int line, const char* func, const char* expr) {
    __disable_irq();
    Peripheral<DMAPeripheral>::enableClock<false>();
    printf("Assertion failed: %s (%s:%d in %s)\r\n", expr, file, line, func);
    while (true) {
        asm volatile("ebreak");
    }
}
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

static void checkStackGuard() {
    // Check the bottom 32 bytes right above _ebss
    uint32_t* guard = &_ebss;
    for (int i = 0; i < 8; ++i) {
        if (guard[i] != 0xDEADBEEF) {
            printf("T"); // to save flash space
            while (true) {
                nop();
            }
        }
    }
}

#endif
int main() {

#ifndef SIMULATOR
    initStackGuard();
    // SetupDebugPrintf from ch32fun
    *DMDATA1 = 0x00;
    *DMDATA0 = 0x80;
#endif
    Clock::setupHighSpeed();
    Port::enableGPIO();
    Port::enableAFIO<true>();
    Peripheral<DMAPeripheral>::enableClock<true>();

    Clock::enableSystickCounter(true, false);
    enableADCPC4();

#ifndef SIMULATOR
    PeripheralConfig::SPI::setup();
    PeripheralConfig::ST7735::setup();
#endif

    using Pipes = ScreensaverT;
    Pipes::setFlushFunction(
        [](const u8* tile, const u32 left, const u32 right, const u32 top, const u32 bottom, const u32 width, const u32 height, u32 area) {
            u16 line[Pipes::kTileWidth];
            PeripheralConfig::ST7735::beginStream(left, top, right - 1, bottom - 1);
            for (u32 y = 0; y < height; y++) {
                for (u32 x = 0; x < width; ++x) {
                    line[x] = Pipes::getPixelColorFromTileColor(tile[y * width + x]);
                }
                PeripheralConfig::ST7735::writeStream(line, width);
            }
            PeripheralConfig::ST7735::endStream();
        }
    );

    static constexpr auto placePipes = []() __attribute((noinline)) {
        setRandomSeedFromADC();
        for (int i = 0; i < 4; ++i) {
            u32 x,y,z;
            do {
                x = Random::index(10);
                y = Random::index(10);
                z = Random::index(10);
            } while (Pipes::hasNeighborsOrTaken(x, y, z));
            Pipes::setPipeCoords(i, x, y, z);
        }
    };
    static constexpr auto fillWithBlack = []() __attribute((noinline)) {
        //Could change these to something else to accommodate screens with odd dimensions? these are rare though I think
        static_assert(ScreensaverConfig::kScreenSaverWidth % 8 == 0, "Width of the screen must be divisible by 8");
        static_assert(ScreensaverConfig::kScreenSaverHeight % 8 == 0, "Height of the screen must be divisible by 8");
        constexpr i32 tilesHorizontally = ScreensaverConfig::kScreenSaverWidth / 8;
        constexpr i32 tilesVertically = ScreensaverConfig::kScreenSaverHeight / 8;
        for (i32 d = 0; d < tilesVertically + tilesHorizontally - 1; ++d) {
            const i32 minCol = (d >= tilesVertically) ? (d - tilesVertically + 1) : 0;
            i32 row = (d >= tilesHorizontally) ? (d - tilesHorizontally + 1) : 0;
            i32 col = std::min(d, tilesHorizontally - 1);

            for (; col >= minCol; --col, ++row) {
                PeripheralConfig::ST7735::fill(col * 8, row * 8, col * 8 + 7, row * 8 + 7, 0);
            }
            Clock::sleepBusyMs(45);
        }
    };

    placePipes();
    while (true) {
        const u32 frameStart = Clock::getCounterValue();
        const bool needsReset = Pipes::step();
        if (needsReset) {
            Clock::sleepBusyMs(1500);
            // clear the screen via 8x8 diagonal tiles
            fillWithBlack();
            placePipes();
        }
#ifndef SIMULATOR
        checkStackGuard();
#endif
        fpsLimit<20>(frameStart);
    }
}

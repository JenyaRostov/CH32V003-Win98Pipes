#pragma once
#include "clock.hpp"
#include "global_interrupt_guard.hpp"
#include "pin.hpp"
#include "port.hpp"
#include "utils.hpp"
#include <chrono>
// These options are software spi specific.
struct SoftwareSPIConfig {
    Pin SCLK;
    Pin MOSI;
    Pin MISO;
    Pin CS;
    u32 ClockSpeedHz;
};
// Mostly for learning SPI. Does not support slave mode AND is write-only
template <
    SoftwareSPIConfig Config,
    StructuralDuration<std::micro> ChipSelectSetupTime,
    StructuralDuration<std::micro> ChipSelectHoldTime,
    InterruptSafetyPolicy InterruptPolicy>
class SoftwareSPI {
public:
    static void setup() {
        CSPort.setPinsConfig(PinConfig(PinMode::Output2Mhz, PinCnf::UniversalPushPullOutput, true, Config.CS));

        SCLKPort.setPinsConfig(PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, Config.SCLK));

        MOSIPort.setPinsConfig(PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, Config.MOSI));

        MISOPort.setPinsConfig(PinConfig(PinMode::Input, PinCnf::FloatingInput, false, Config.MISO));
    }
    static void beginTransaction() {
        CSPort.resetPinsAtomic(Config.CS);
        Clock::sleepBusy(ChipSelectSetupTime.ticks);
    }

    static void endTransaction() {
        Clock::sleepBusy(ChipSelectHoldTime.ticks);
        CSPort.setPinsAtomic(Config.CS);
    }
    // Blocking, two-way transfer
    static u8 transfer(const u8 data) {
        auto guard = getInterruptGuard<InterruptPolicy>();
        for (int i = 7; i >= 0; i--) {
            const u8 bit = (data >> i) & 1;
            if (bit) {
                MOSIPort.setPinsAtomic(Config.MOSI);
            } else {
                MOSIPort.resetPinsAtomic(Config.MOSI);
            }
            sleepForHalfCycle();
            SCLKPort.setPinsAtomic(Config.SCLK);
            // TODO: MISO
            const u8 misoBit = MISOPort.template readPinValue<Config.MISO>();
            sleepForHalfCycle();
            SCLKPort.resetPinsAtomic(Config.SCLK);
        }
        return 0;
    }

private:
    static void sleepForHalfCycle() {
        // TODO: Nanosecond support
        Clock::sleepBusy(HalfCycleUs);
    }

    static constexpr u32 HalfCycleUs = 1.0 / Config.ClockSpeedHz * 1'000'000 / 2;
    static_assert(HalfCycleUs > 0, "ClockSpeedHz too high for microsecond resolution!");

    static constexpr auto SCLKPort = Port::fromPin<Config.SCLK>();
    static constexpr auto MOSIPort = Port::fromPin<Config.MOSI>();
    static constexpr auto MISOPort = Port::fromPin<Config.MISO>();
    static constexpr auto CSPort = Port::fromPin<Config.CS>();
};
#pragma once
#include "pin.hpp"
#include "port.hpp"
#include "utils.hpp"
#include "clock.hpp"
#include "global_interrupt_guard.hpp"
#include <chrono>
//TODO: Slave mode
//Mostly for learning SPI
template <Pin SCLK, Pin MOSI, Pin MISO, Pin CS, u32 ClockSpeedHz, StructuralDuration<std::micro> ChipSelectSetupTime, StructuralDuration<std::micro> ChipSelectHoldTime,
InterruptSafetyPolicy InterruptPolicy>
class SoftwareSPI {
public:
    static void setup() {
        //TODO: Slave mode
        CSPort.setPinsConfig(PinConfig(PinMode::Output2Mhz, PinCnf::UniversalPushPullOutput, true, CS));

        SCLKPort.setPinsConfig(PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, SCLK));

        MOSIPort.setPinsConfig(PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, MOSI));

        MISOPort.setPinsConfig(PinConfig(PinMode::Input, PinCnf::FloatingInput, false, MISO));
    }
    static void beginTransaction() {
        CSPort.resetPinsAtomic(CS);
        Clock::sleepBusy(ChipSelectSetupTime.ticks);
    }

    static void endTransaction() {
        Clock::sleepBusy(ChipSelectHoldTime.ticks);
        CSPort.setPinsAtomic(CS);
    }
    //Blocking, two way transfer
    static u8 transfer(const u8 data) {
        auto guard = getInterruptGuard<InterruptPolicy>();
        for (int i = 7; i >= 0; i--) {
            const u8 bit = (data >> i) & 1;
            if (bit) {
                MOSIPort.setPinsAtomic(MOSI);
            } else {
                MOSIPort.resetPinsAtomic(MOSI);
            }
            sleepForHalfCycle();
            SCLKPort.setPinsAtomic(SCLK);
            //TODO: MISO
            const u8 misoBit = MISOPort.template readPinValue<MISO>();
            sleepForHalfCycle();
            SCLKPort.resetPinsAtomic(SCLK);
        }
        return 0;
    }

private:

    static void sleepForHalfCycle() {
        //TODO: Nanosecond support
        Clock::sleepBusy(HalfCycleUs);
    }

    static constexpr u32 HalfCycleUs = 1.0 / ClockSpeedHz * 1'000'000 / 2;
    static_assert(HalfCycleUs > 0, "ClockSpeedHz too high for microsecond resolution!");

    static constexpr auto SCLKPort = Port::fromPin<SCLK>();
    static constexpr auto MOSIPort = Port::fromPin<MOSI>();
    static constexpr auto MISOPort = Port::fromPin<MISO>();
    static constexpr auto CSPort = Port::fromPin<CS>();
};
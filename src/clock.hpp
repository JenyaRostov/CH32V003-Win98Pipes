#pragma once
#include "global_interrupt_guard.hpp"
#include "interrupts.hpp"
#include "peripheral.hpp"
#include "port.hpp"
#include "register_flag.hpp"
#include "regs.hpp"
#include "utils.hpp"
#include <tuple>
#ifdef SIMULATOR
#include <thread>
#include <chrono>
#endif
class Clock {
public:
    using ConfigureFunc = void (*)();
    struct Timer2 {
        enum class InterruptFlag { UIF, CC1IF, CC2IF, CC3IF, CC4IF };
        enum class ChannelFlag { CC1 = 0x1, CC2 = 0x2, CC3 = 0x4, CC4 = 0x8 };
        static void enable(const bool enabled, const ConfigureFunc configureFunc) {
            if (enabled) {
                Peripheral<Tim2Peripheral>::enableClock<true>();
                Peripheral<Tim2Peripheral>::reset();
                configureFunc();
                TIM2_SWEVGR::setBitsDirect(TIM2_SWEVGR::UG{true}); // force an update event
                TIM2_INTFR::setBitsDirect(
                    TIM2_INTFR::UIF{0}); // TODO: Change to ClearFlag or something like that for
                                         // more readability. same down below
                // TIM2_DMAINTENR::setBitsRMW(TIM2_DMAINTENR::UIE{true}); //TODO: RETURN THAT
                Interrupts::enableInterrupt<PFIC_IENR::TIM2_ENABLE>(true);
                TIM2_CTLR1::setBitsRMW(TIM2_CTLR1::CounterEnable{true});
            } else {
                TIM2_CTLR1::setBitsRMW(TIM2_CTLR1::CounterEnable{false});
                TIM2_DMAINTENR::setBitsRMW(TIM2_DMAINTENR::UIE{false});
                TIM2_INTFR::setBitsDirect(TIM2_INTFR::UIF{0});
                Interrupts::clearPendingPFIC<PFIC_IPRR::TIM2_CLEAR>();
                Interrupts::enableInterrupt<PFIC_IENR::TIM2_ENABLE>(false);
                Peripheral<Tim2Peripheral>::enableClock<false>();
            }
        }

        // targetFiringInterval is microseconds.
        // This high-level operation will set both the prescaler and auto reload value in such a way
        // that an interrupt is generated every targetFiringInterval microseconds.
        static void configureAsSimpleTimer(const u16 targetFiringInterval) {
            // assumes a mhz-range clockFrequency
            *TIM2_PSC::self() = (clockFrequency / 1'000'000) - 1;
            *TIM2_ATRLR::self() = targetFiringInterval - 1;
        }

        template <ChannelFlag Channels, bool Enabled>
        [[ALWAYS_INLINE_ATTR]]
        // Enables or disables compare channel interrupts. Does not set compare value
        static void enableCompareChannelInterrupts() {
            constexpr auto interruptBits = concatBits<
                bitIf<TIM2_DMAINTENR::CC1IE{Enabled}, hasFlag(Channels, ChannelFlag::CC1)>(),
                bitIf<TIM2_DMAINTENR::CC2IE{Enabled}, hasFlag(Channels, ChannelFlag::CC2)>(),
                bitIf<TIM2_DMAINTENR::CC3IE{Enabled}, hasFlag(Channels, ChannelFlag::CC3)>(),
                bitIf<TIM2_DMAINTENR::CC4IE{Enabled}, hasFlag(Channels, ChannelFlag::CC4)>()>();

            {
                // This code is reachable at the same time from both software UART RX (either timer
                // or EXTI) and from TX (sendByte/s)
                GlobalInterruptGuard guard;
                TIM2_DMAINTENR::setBitsRMW(interruptBits);
                if constexpr (Enabled) {
                    enabledCompareChannels = static_cast<ChannelFlag>(
                        static_cast<u8>(enabledCompareChannels) | static_cast<u8>(Channels));
                } else {
                    enabledCompareChannels = static_cast<ChannelFlag>(
                        static_cast<u8>(enabledCompareChannels) & ~static_cast<u8>(Channels));
                }
            }
        }

        template <ChannelFlag Channel>
        [[ALWAYS_INLINE_ATTR]]
        static void setChannelCompareValue(const u16 value) {
            if constexpr (Channel == ChannelFlag::CC1) {
                TIM2_CHCVR::setBit(TIM2_CHCVR::TIM2_CH1CVR{value});
            } else if constexpr (Channel == ChannelFlag::CC2) {
                TIM2_CHCVR::setBit(TIM2_CHCVR::TIM2_CH2CVR{value});
            } else if constexpr (Channel == ChannelFlag::CC3) {
                TIM2_CHCVR::setBit(TIM2_CHCVR::TIM2_CH3CVR{value});
            } else if constexpr (Channel == ChannelFlag::CC4) {
                TIM2_CHCVR::setBit(TIM2_CHCVR::TIM2_CH4CVR{value});
            } else {
                static_assert(false, "Pass a valid Channel value.");
            }
        }
        template <ChannelFlag Channels>
        [[RELEASE_INLINE_ATTR]]
        // counterTickInterval - interval in microseconds
        static void configureAsCompareTimer(const u16 counterTickInterval) {
            if constexpr (static_cast<u8>(Channels) == 0) {
                return;
            }
            *TIM2_PSC::self() = (clockFrequency * counterTickInterval / 1000000) - 1;
            // set all channels to necessary mode
            constexpr auto createBitsLambda =
                []<IsValidBitStruct SRegister, IsValidBitStruct MRegister,
                   IsValidBitStruct PERegister, bool Run>() {
                    // output mode, freeze, disable preload (as specified in datasheet)
                    if constexpr (Run) {
                        return std::make_tuple(SRegister{0b000}, MRegister{false},
                                               PERegister{false});
                    } else {
                        return std::tuple{};
                    }
                };
            constexpr auto hasC1 = hasFlag(Channels, ChannelFlag::CC1);
            constexpr auto hasC2 = hasFlag(Channels, ChannelFlag::CC2);
            constexpr auto hasC3 = hasFlag(Channels, ChannelFlag::CC3);
            constexpr auto hasC4 = hasFlag(Channels, ChannelFlag::CC4);

            auto ch0Bits =
                createBitsLambda.template
                operator()<TIM2_CHCTLR1::CC1S, TIM2_CHCTLR1::OC1M, TIM2_CHCTLR1::OC1PE, hasC1>();
            auto ch1Bits =
                createBitsLambda.template
                operator()<TIM2_CHCTLR1::CC2S, TIM2_CHCTLR1::OC2M, TIM2_CHCTLR1::OC2PE, hasC2>();

            auto ch2Bits =
                createBitsLambda.template
                operator()<TIM2_CHCTLR2::CC3S, TIM2_CHCTLR2::OC3M, TIM2_CHCTLR2::OC3PE, hasC3>();
            auto ch3Bits =
                createBitsLambda.template
                operator()<TIM2_CHCTLR2::CC4S, TIM2_CHCTLR2::OC4M, TIM2_CHCTLR2::OC4PE, hasC4>();

            std::apply([](auto&&... args) { TIM2_CHCTLR1::setBitsRMW(args...); },
                       std::tuple_cat(ch0Bits, ch1Bits));

            std::apply([](auto&&... args) { TIM2_CHCTLR2::setBitsRMW(args...); },
                       std::tuple_cat(ch2Bits, ch3Bits));
        }

        [[ALWAYS_INLINE_ATTR]]
        static auto getInterruptFlag() {
            return RegisterFlag<TIM2_INTFR, InterruptFlag, TIM2_INTFR::StorageType,
                                RegisterClearOperation::W0C>{};
        }

        [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
        static bool isCompareChannelEnabled(const ChannelFlag channel) {
            return (static_cast<u8>(enabledCompareChannels) & static_cast<u8>(channel)) != 0;
        }

        template <ChannelFlag Channel>
        [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
        static bool isCompareChannelEnabled() {
            return isCompareChannelEnabled(Channel);
        }

        template <bool Enabled>
        [[ALWAYS_INLINE_ATTR]]
        static void enable(const ConfigureFunc configureFunc) {
            enable(Enabled, configureFunc);
        }

        [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
        static u16 getCounterValue() {
            return TIM2_CNT::value();
        }

    private:
        inline static volatile ChannelFlag enabledCompareChannels{};
    };

    [[ALWAYS_INLINE_ATTR]]
    static void enablePLL(const bool enabled) {
        isPLLEnabled = enabled;
        CLOCK_CTRL::setBitsRMW(CLOCK_CTRL::PLLEnabled{enabled});
    }

    [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
    static bool isPLLReady() {
        return CLOCK_CTRL::getBits(CLOCK_CTRL::PLLReady{}) != 0;
    }

    [[ALWAYS_INLINE_ATTR]]
    static void enableSystickCounter(const bool enabled, const bool usePrescaler) {
#ifndef SIMULATOR
        SYSTICK_CTRL::setBitsRMW(SYSTICK_CTRL::Enabled{enabled},
                                 SYSTICK_CTRL::DisablePrescaler{!usePrescaler});
#endif
    }

    [[RELEASE_INLINE_ATTR]]
    static void setupHighSpeed() {
#ifndef SIMULATOR
        FLASH_ACTLR::setBitsRMW(FLASH_ACTLR::LatencyState{1}); // 1 wait

        enablePLL(true);
        while (!isPLLReady()) {}
        RCC_CFGR0::setBitsRMW(RCC_CFGR0::SystemClockSRC{0b10}, // pll as source
                              RCC_CFGR0::HBPrescaler{0b000}    // disabled
        );
        clockFrequency = 48'000'000; // 48mhz
        ticksPerUs = 48;
#endif
    }

    [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
    static u32 getCounterValue() {
#ifdef SIMULATOR
        return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#else
        return SYSTICK_COUNTER::value();
#endif
    }

    [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
    static u32 getClockFrequency() {
        return clockFrequency;
    }

    [[NO_INLINE_ATTR]]
    static void sleepBusyTicks(u32 ticks) {
#ifdef SIMULATOR
        std::this_thread::sleep_for(std::chrono::microseconds(ticks));
#else
        if (ticks == 0) {
            return;
        }
        const u32 start = getCounterValue();
        const u32 end = start + (ticks);

        while (static_cast<i32>(end - (getCounterValue())) > 0) {
            __asm volatile("nop");
        }
#endif
    }
    // no overflow check, just dont pass very big values here.
    //TODO: Add std::micro overload
    [[NO_INLINE_ATTR]]
    static void sleepBusy(u32 us) {
        if (us == 0) {
            return;
        }
        const u32 start = getCounterValue();
        const u32 end = start + (ticksPerUs * us);

        while (static_cast<i32>(end - (getCounterValue())) > 0) {
            __asm volatile("nop");
        }
    }

    [[ALWAYS_INLINE_ATTR]]
    static void sleepBusyMs(const u32 ms) {
        sleepBusy(ms * 1000);
    }

    static u32 getTicksPerUs() {
#ifdef SIMULATOR
        return 1;
#else
        return ticksPerUs;
#endif
    }
private:
    inline static volatile bool isPLLEnabled; // to not check every time we want to sleep. 0 at init
    inline static volatile u32 clockFrequency =
        8'000'000; // 8mhz, by default divided by 3 from 24mhz HSI
    inline static volatile u32 ticksPerUs = 8;
};

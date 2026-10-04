#pragma once
#include "../../ch32fun/ch32fun/ch32fun.h"
#include "clock.hpp"
#include "pin.hpp"
#include "port.hpp"
#include "regs.hpp"
#include <array>
#include <atomic>


template <Pin RXPin, Pin TXPin, u32 BufferSize, u32 BaudRate>
class SoftwareUART {

public:
    [[RELEASE_INLINE_ATTR]]
    static void setup() {
        txPort.setPinsAtomic(txPinIndex); // UP by default
        rxPort.setPinsConfig(PinConfig(PinMode::Input,
                                       PinCnf::WithPullUpAndPullDownModeInput,
                                       rxPinIndex));
        txPort.setPinsConfig(PinConfig(
            PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, txPinIndex));
        // TODO: Set pull up mode on rxPort via GPIOx_OUTDR
    }

    //Naive: completely blocks the CPU during sending
    /*[[NO_INLINE_ATTR]]
    static void sendByte(const u8 byte) {
        txPort.resetPinsAtomic(txPinIndex);
        const u32 bitLength = txBitLength;
        Clock::sleepBusy(bitLength);
#pragma GCC unroll 8
        for (u8 i = 0; i < 8; i++) {
            const u8 bit = (byte >> i) & 1;
            //TODO: Can be optimized to remove the branch
            // Since set and reset registers are nearby we can just calculate
the final address here if (bit) { txPort.setPinsAtomic(txPinIndex); } else {
                txPort.resetPinsAtomic(txPinIndex);
            }
            Clock::sleepBusy(bitLength);
        }
        txPort.setPinsAtomic(txPinIndex);
        Clock::sleepBusy(bitLength);
    }

    [[NO_INLINE_ATTR]]
    static void sendString(const char* str) {
        //unsafe by definition
        while (*str) {
            sendByte(*str);
            str++;
        }
    }*/

    /*[[ALWAYS_INLINE_ATTR]] static u32 irqLock() {
        u32 m = __get_MSTATUS();
        __asm volatile("csrci mstatus, 8" ::: "memory");   // MIE = 0
        return m & 0x8;
    }
    [[ALWAYS_INLINE_ATTR]] static void irqUnlock(u32 wasEnabled) {
        if (wasEnabled) __asm volatile("csrsi mstatus, 8" ::: "memory");
    }*/
    //Non-blocking variant of sendByte
    //Calling from ISR is NOT allowed. (TODO: for that interrupts must be disabled in txWrite) step
    //TODO: Test more baud rates
    [[NO_INLINE_ATTR]]
    static void sendByteNonBlocking(const u8 byte) {
        const u32 write = txWriteCounter.load(std::memory_order::relaxed);
        txBuffer[write & (BufferSize - 1)] = byte;

        //Barrier so the compiler can't move array write under the counter increment.
        //In the future if nested interrupts are enabled OR we want to call this function from ISR a critical section must be implemented
        std::atomic_signal_fence(std::memory_order::release);
        txWriteCounter.store(write + 1, std::memory_order::relaxed);
        if (txState == TXState::IDLE) {
            txState = TXState::START;
            enableTXTimer<true>();
        }
    }

    static bool tryReadByte(u8& outByte) {
        //TODO: TIM2 can have multiple compare output channels, we can use that instead of just using the entire timer
    }
    //TODO: Move interrupt handler to another .cpp file

    [[ALWAYS_INLINE_ATTR]]
    static void onTimerInterrupt() {
        TXState state = txState;
        if (state == TXState::IDLE) {
            return;
        }
        if (state == TXState::START) {
            txPort.resetPinsAtomic(txPinIndex);
            txState = TXState::BIT0;
            u32 read = txReadCounter;
            const u32 behind = txWriteCounter - read;
            if (behind > BufferSize) {
                read += behind - BufferSize;
            }
            currentTxByte = txBuffer[read & (BufferSize - 1)];
            ++read;
            txReadCounter = read;
            return;
        }

        if (state == TXState::RESET) {
            txPort.setPinsAtomic(txPinIndex);
            if ((txWriteCounter - txReadCounter) > 0) {
                txState = TXState::START;
                return;
            } else {
                //TODO:
                enableTXTimer<false>();
                txState = TXState::IDLE;
                return;
            }
        } else {
            const u8 bit = (currentTxByte >> (static_cast<u8>(state) - 2)) & 1;
            //TODO: can be optimized to remove branch
            if (bit) {
                txPort.setPinsAtomic(txPinIndex);
            } else {
                txPort.resetPinsAtomic(txPinIndex);
            }
        }

        txState = static_cast<TXState>(static_cast<u8>(state) + 1);
    }

private:
    enum class TXState : u8 {
        IDLE,
        START,
        BIT0,
        BIT1,
        BIT2,
        BIT3,
        BIT4,
        BIT5,
        BIT6,
        BIT7,
        RESET
    };

    template <bool Enabled>
    [[ALWAYS_INLINE_ATTR]]
    static void enableTXTimer() {
        Clock::Timer2::enable<Enabled>(
            []() { Clock::Timer2::configureAsSimpleTimer(txBitLength); });
    }

    static constexpr auto rxPort = Port::fromPin<RXPin>();
    static constexpr auto txPort = Port::fromPin<TXPin>();
    static constexpr u8 rxPinIndex = static_cast<u8>(RXPin) & 0b11111;
    static constexpr u8 txPinIndex = static_cast<u8>(TXPin) & 0b11111;

    static constexpr u32 txBitLength = (1000000 + (BaudRate / 2)) / BaudRate; //in microseconds
    static inline std::array<u8, BufferSize> txBuffer;
    static inline std::array<u8, BufferSize> rxBuffer;
    static volatile inline u8 currentTxByte;
    static volatile inline u32 txReadCounter;
    static inline std::atomic<u32> txWriteCounter;
    static volatile inline TXState txState = TXState::IDLE;

    //TODO: when baud >= 38400 need to switch to timer ticks, instead of microseconds (to avoid error)
};

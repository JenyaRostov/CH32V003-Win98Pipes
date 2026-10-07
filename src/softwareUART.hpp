#pragma once
#include "../../ch32fun/ch32fun/ch32fun.h"
#include "clock.hpp"
#include "pin.hpp"
#include "port.hpp"
#include "regs.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

//This implementation is mostly a learning exercise to understand UART and timers/interrupts.
//Shouldn't be used in production really. Running this implementation in this scenario:
//a python script saturates a specified baud rate (say 9600) with 8 byte (2 u32 numbers) requests
//every request gets a response - 4 byte sum of these 2 numbers
//this works for a while. After that some timer misalignment happens (probably due to both tx and rx being active)
//and for that reason (and others) HardwareUART should be used.
template <Pin RXPin, Pin TXPin, u32 BufferSize, u32 BaudRate>
class SoftwareUART {
    using Timer = Clock::Timer2;

public:
    [[RELEASE_INLINE_ATTR]]
    // Uses CC1 and CC2 for TX and RX respectively
    static void setup() {
        txPort.setPinsAtomic(txPinIndex); // UP by default
        rxPort.setPinsConfig(
            PinConfig(PinMode::Input, PinCnf::WithPullUpAndPullDownModeInput, true, rxPinIndex));
        txPort.setPinsConfig(
            PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, false, txPinIndex));
        Clock::Timer2::enable<true>([]() {
            Clock::Timer2::configureAsCompareTimer<combineFlags(
                Clock::Timer2::ChannelFlag::CC1, Clock::Timer2::ChannelFlag::CC2)>(1);
        });
        Port::enableExternalPinInterrupt<RXPin, true, Port::ExternalInterruptTrigger::Falling>();
    }

    // Calling from ISR is NOT allowed. (TODO: for that interrupts must be disabled in txWrite) step
    // TODO: Test more baud rates
    static void sendByte(const u8 byte) {
        const u32 write = txWriteCounter.load(std::memory_order::relaxed);
        txBuffer[write & (BufferSize - 1)] = byte;

        // Barrier so the compiler can't move array write under the counter increment.
        // In the future if nested interrupts are enabled OR we want to call this function from ISR
        // a critical section must be implemented
        std::atomic_signal_fence(std::memory_order::release);
        txWriteCounter.store(write + 1, std::memory_order::relaxed);
        if (txState == TXState::IDLE) {
            txState = TXState::START;
            {
                auto interruptFlags = Timer::getInterruptFlag();
                interruptFlags.checkAndClear<Timer::InterruptFlag::CC1IF>();
            }
            enableXXTimerAndSetCompareValue<TXFlag, true>(0);
        }
    }

    template <size_t Size>
    static void sendBytes(const char* ptr) {
        u32 write = txWriteCounter.load(std::memory_order::relaxed);
        if constexpr (Size <= 4) {
            #pragma GCC unroll 4
            for (size_t i = 0; i < Size; ++i) {
                txBuffer[write & (BufferSize - 1)] = ptr[i];
                write++;
            }
        } else {
            for (size_t i = 0; i < Size; ++i) {
                txBuffer[write & (BufferSize - 1)] = ptr[i];
                write++;
            }
        }

        std::atomic_signal_fence(std::memory_order::release);
        txWriteCounter.store(write, std::memory_order::relaxed);
        if (txState == TXState::IDLE) {
            txState = TXState::START;
            {
                auto interruptFlags = Timer::getInterruptFlag();
                interruptFlags.checkAndClear<Timer::InterruptFlag::CC1IF>();
            }
            enableXXTimerAndSetCompareValue<TXFlag, true>(0);
        }
    }

    template <typename T>
    static void send(T t) {
        if constexpr (sizeof(T) == 1) {
            sendByte(std::bit_cast<const u8>(t));
        } else {
            sendBytes<sizeof(T)>(reinterpret_cast<char*>(&t));
        }
    }

    [[NO_INLINE_ATTR]]
    static void sendString(const char* str) {
        while (*str) {
            sendByte(*str);
            str++;
        }
    }

    static void sleepForByteWindow() { Clock::sleepBusy(bitLength * 8); }

    static u32 bytesAvailableToRead() {
        return rxWriteCounter.load(std::memory_order::relaxed) -
               getAndAdjustRXReadCounterIfNecessary();
    }

    template <typename T>
    static T read() {
        return std::bit_cast<T>(readRXSlice<T>());
    }

    template <typename T>
    static bool tryRead(T& out) {
        if (bytesAvailableToRead() < sizeof(T)) {
            return false;
        }
        out = read<T>();
        return true;
    }

    [[ALWAYS_INLINE_ATTR]]
    static void onTimerInterrupt() {
        auto flag = Timer::getInterruptFlag();
        if (flag.checkAndClear<Timer::InterruptFlag::CC1IF>() &&
            Timer::isCompareChannelEnabled(TXFlag)) {
            TXState state = txState;
            if (state == TXState::IDLE) {
                return;
            }

            if (state == TXState::START) {
                txPort.resetPinsAtomic(txPinIndex);
                updateCompareChannelValueToNextBit<TXFlag, false>(0);
                txState = TXState::BIT0;
                u32 read = txReadCounter.load(std::memory_order::relaxed);
                const u32 behind = txWriteCounter.load(std::memory_order::relaxed) - read;
                std::atomic_signal_fence(std::memory_order::acquire);
                if (behind > BufferSize) {
                    read += behind - BufferSize;
                    printf("Can not catch up with the write buffer!\n");
                }
                currentTxByte = txBuffer[read & (BufferSize - 1)];
                ++read;
                txReadCounter.store(read, std::memory_order::relaxed);
                return;
            }

            if (state == TXState::RESET) {
                txPort.setPinsAtomic(txPinIndex);
                updateCompareChannelValueToNextBit<TXFlag, false>(0);
                if ((txWriteCounter.load(std::memory_order::relaxed) -
                     txReadCounter.load(std::memory_order::relaxed)) > 0) {
                    txState = TXState::START;
                    return;
                } else {
                    txState = TXState::IDLE;
                    return;
                }
            } else {
                const u8 bit = (currentTxByte >> (static_cast<u8>(state) - 2)) & 1;
                if (bit) {
                    txPort.setPinsAtomic(txPinIndex);
                } else {
                    txPort.resetPinsAtomic(txPinIndex);
                }
                updateCompareChannelValueToNextBit<TXFlag, false>(0);
            }

            txState = static_cast<TXState>(static_cast<u8>(state) + 1);
        }
        if (flag.checkAndClear<Clock::Timer2::InterruptFlag::CC2IF>() &&
            Timer::isCompareChannelEnabled(RXFlag)) {
            RXState state = rxState;

            if (state == RXState::IDLE) {
                return;
            }

            if (state == RXState::RESET) {
                enableXXTimerAndSetCompareValue<RXFlag, false>(0);
                Port::enableExternalPinInterrupt<RXPin, true,
                                                 Port::ExternalInterruptTrigger::Falling>();
                u32 write = rxWriteCounter.load(std::memory_order::relaxed);
                rxBuffer[write++ & (BufferSize - 1)] = currentRXByte;
                std::atomic_signal_fence(std::memory_order::release);
                rxWriteCounter.store(write, std::memory_order::relaxed);

                rxState = RXState::IDLE;
                return;
            }

            const u8 bitIndex = static_cast<u8>(state) - 1;
            const u8 portValue = rxPort.template readPinValue<RXPin>();
            updateCompareChannelValueToNextBit<RXFlag, false>(0);
            currentRXByte = (currentRXByte | (portValue << bitIndex));

            rxState = static_cast<RXState>(static_cast<u8>(state) + 1);
        }
    }

    static void onEXTIInterrupt() {
        auto flag = Port::getEXTIInterruptFlag();
        if (flag.checkAndClear<Port::pinToIndex(RXPin)>()) {
            currentRXByte = 0;
            Port::enableExternalPinInterrupt<RXPin, false,
                                             Port::ExternalInterruptTrigger::Falling>();
            rxState = RXState::BIT0;

            // reset interrupt flag (even though the interrupt is disabled ch32v003 still sets the
            // flag)
            {
                auto interruptFlags = Timer::getInterruptFlag();
                interruptFlags.checkAndClear<Timer::InterruptFlag::CC2IF>();
            }
            enableXXTimerAndSetCompareValue<RXFlag, true>(
                bitLength / 2); // 1.5 bits so we always sample in the middle
        }
    }

private:
    static constexpr auto TXFlag = Timer::ChannelFlag::CC1;
    static constexpr auto RXFlag = Timer::ChannelFlag::CC2;

    enum class TXState : u8 { IDLE, START, BIT0, BIT1, BIT2, BIT3, BIT4, BIT5, BIT6, BIT7, RESET };

    enum class RXState : u8 {
        IDLE,
        BIT0,
        BIT1,
        BIT2,
        BIT3,
        BIT4,
        BIT5,
        BIT6,
        BIT7,
        RESET,
    };

    template <Timer::ChannelFlag Flag, bool RelativeToCurrentCounter>
    static void updateCompareChannelValueToNextBit(const u16 compareValueAddition) {
        u16 compareValue {};
        if constexpr (RelativeToCurrentCounter) {
            const u16 currCompare = Timer::getCounterValue();
            compareValue = static_cast<u16>(currCompare + bitLength) + compareValueAddition;
        } else {
            if constexpr (Flag == TXFlag) {
                compareValue = static_cast<u16>(lastTXCompareChannelValue + bitLength) + compareValueAddition;
            } else {
                compareValue = static_cast<u16>(lastRXCompareChannelValue + bitLength) + compareValueAddition;
            }
        }
        if constexpr (Flag == TXFlag) {
            lastTXCompareChannelValue = compareValue;
        } else {
            lastRXCompareChannelValue = compareValue;
        }
        Timer::setChannelCompareValue<Flag>(compareValue);
    }

    template <Timer::ChannelFlag Flag, bool Enabled>
    [[ALWAYS_INLINE_ATTR]]
    static void enableXXTimerAndSetCompareValue(const u16 compareValueAddition) {
        // timer ticks every 1 us
        if constexpr (Enabled) {
            updateCompareChannelValueToNextBit<Flag, true>(compareValueAddition);
        }
        Timer::enableCompareChannelInterrupts<Flag, Enabled>();
    }

    static u32 getAndAdjustRXReadCounterIfNecessary() {
        u32 read = rxReadCounter.load(std::memory_order::relaxed);
        const u32 write = rxWriteCounter.load(std::memory_order::relaxed);
        std::atomic_signal_fence(std::memory_order::acquire);
        const u32 behind = write - read;
        if (behind > BufferSize) {
            read += behind - BufferSize;
            printf("Can not catch up with the read buffer!\n");
        }
        rxReadCounter.store(read, std::memory_order::relaxed);
        return read;
    }
    template <typename T>
    static std::array<u8, sizeof(T)> readRXSlice() {
        const u32 read = rxReadCounter.load(std::memory_order::relaxed) & (BufferSize - 1);
        rxReadCounter.store((rxReadCounter.load(std::memory_order::relaxed) + sizeof(T)), std::memory_order::relaxed);
        const u32 bytesToEnd = BufferSize - read;
        std::array<u8, sizeof(T)> temp;

        if (bytesToEnd >= sizeof(T)) {
            std::memcpy(temp.data(), rxBuffer.data() + read, sizeof(T));
        } else {
            std::memcpy(temp.data(), rxBuffer.data() + read, bytesToEnd);
            const u32 left = sizeof(T) - bytesToEnd;
            std::memcpy(temp.data() + bytesToEnd, rxBuffer.data(), left);
        }

        return temp;
    }

    static constexpr auto rxPort = Port::fromPin<RXPin>();
    static constexpr auto txPort = Port::fromPin<TXPin>();
    static constexpr u8 rxPinIndex = static_cast<u8>(RXPin) & 0b11111;
    static constexpr u8 txPinIndex = static_cast<u8>(TXPin) & 0b11111;

    static constexpr u32 bitLength = (1000000 + (BaudRate / 2)) / BaudRate; // in microseconds
    inline static std::array<u8, BufferSize> txBuffer;
    inline static std::array<u8, BufferSize> rxBuffer;
    static volatile inline u8 currentTxByte;
    static volatile inline u8 currentRXByte;

    static volatile inline std::atomic<u32> txReadCounter;
    inline static std::atomic<u32> txWriteCounter;

    static volatile inline std::atomic<u32> rxReadCounter;
    static volatile inline std::atomic<u32> rxWriteCounter;

    static volatile inline u16 lastTXCompareChannelValue{0};
    static volatile inline u16 lastRXCompareChannelValue{0};

    static volatile inline TXState txState = TXState::IDLE;
    static volatile inline RXState rxState = RXState::IDLE;

    // TODO: when baud >= 38400 need to switch to timer ticks, instead of microseconds (to avoid
    // error)
};

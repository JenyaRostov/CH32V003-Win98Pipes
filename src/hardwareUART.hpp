#pragma once
#include "clock.hpp"
#include "dma.hpp"
#include "monotonic_ring_buffer.hpp"
#include "peripheral.hpp"
#include "pin.hpp"
#include "port.hpp"
#include "regs.hpp"
#include <array>
#include <cstdio>
#include <cstring>

template <typename T>
concept CString = std::same_as<std::decay_t<T>, const char*> ||
              std::same_as<std::decay_t<T>, char*>;

template <Pin RXPin, Pin TXPin, u32 BufferSize, u32 BaudRate>
class HardwareUART {
    using RXDMA = DMA<5>;
public:
    [[RELEASE_INLINE_ATTR]]
    // unlike in SoftwareUART RXPin, TXPin are ignored and only kept for
    // compatability with its signature.
    // AFIO must be enabled.
    static void setup() {
        // no support for remapping atm
        Port::PD.setPinsConfig(PinConfig(PinMode::Input, PinCnf::FloatingInput, false, Pin::PD_6),
                               PinConfig(PinMode::Output30MHz,
                                         PinCnf::AlternativeFunctionPushPullOutput, false,
                                         Pin::PD_5));
        Peripheral<USART1Peripheral>::enableClock<true>();
        Peripheral<USART1Peripheral>::reset();

        Ctrl1::setBitsRMW(Ctrl1::USARTEnable{true});
        Ctrl1::setBitsRMW(Ctrl1::ReceiverEnable{true}, Ctrl1::TransmitterEnable{true},
                          Ctrl1::TXEmptyInterruptEnable{true});
        Ctrl3::setBitsRMW(Ctrl3::DMARXEnable{true}, Ctrl3::DMATXEnable{false});

        const u32 clock = Clock::getClockFrequency();

        // TODO: Convert to FixedPointUnit class (Q24/8, etc)
        // usartdiv = clockFreq / BaudRate * 16
        //TODO: Move BRR before USART enable?
        const u32 usartDivX16 = (clock + (BaudRate / 2)) / BaudRate;

        u32 intPart = usartDivX16 / 16;
        u8 fraction = static_cast<u8>(usartDivX16 % 16);

        if (fraction >= 16) {
            fraction = 0;
            intPart += 1;
        }

        USART_BRR::setBitsDirect(USART_BRR::DIVFraction{fraction},
                                 USART_BRR::DIVMantissa{static_cast<u16>(intPart)});
        // setup dma (RX uses channel 5). dma is not recommended for TX due to setup overhead and
        // such (its preferable use is streaming)
        RXDMA::configure(
            DMA_CFGREnums::ChannelPriority::High, DMA_CFGREnums::MemoryAddressWidth::Bits8,
            DMA_CFGREnums::PeripheralAddressWidth::Bits8, true, false, true,
            DMA_CFGREnums::DataTransferDirection::FromPeripheral, static_cast<u16>(BufferSize),
            reinterpret_cast<volatile void*>(USART_DATAR::Addr), rxBuffer.data(),
            DMA_CFGREnums::InterruptsEnabled::Enabled, DMA_CFGREnums::TCIE::Enabled,
            onDMAInterrupt);

        RXDMA::enable();
        Interrupts::enableInterrupt<PFIC_IENR::USART_ENABLE>(true);
    }

    //interrupt-less version. should NEVER be used with the non-blocking one
    static void sendByteBlocking(const u8 byte) {
        while (!USART_STATR::getBit<USART_STATR::TXE>()){}
        USART_DATAR::setValue(byte);
    }

    static void sendByte(const u8 byte) {
        // critical section because this code is not reentrant (due to lack of atomics extension on
        // ch32v003)
        GlobalInterruptGuard guard;
        txBuffer.write(byte);
        if (isTXIdle) {
            startTXAndFlushByte();
        }
    }

    template <size_t Size>
    static void sendBytes(const char* ptr) {
        GlobalInterruptGuard guard;
        txBuffer.template write<Size>(ptr);
        if (isTXIdle) {
            startTXAndFlushByte();
        }
    }

    template <typename T>
    static void send(T data) {
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        if constexpr (sizeof(T) == 1) {
            sendByte(std::bit_cast<const u8>(data));
        } else {
            sendBytes<sizeof(T)>(reinterpret_cast<char*>(&data));
        }
    }

    [[NO_INLINE_ATTR]]
    static void sendString(const char* str) {
        while (*str) {
            sendByte(*str);
            str++;
        }
    }

    [[NO_INLINE_ATTR]]
    static void sendStringBlocking(const char* str) {
        while (*str) {
            sendByteBlocking(*str);
            str++;
        }
    }

    template <CString... Strings>
    [[NO_INLINE_ATTR]]
    static void sendStringsBlocking(const Strings... strings) {
        constexpr size_t size = sizeof...(Strings);
        const std::array<const char*, size> arr{ static_cast<const char*>(strings)... };
        for (const char* str : arr) {
            while (*str) {
                sendByteBlocking(*str);
                ++str;
            }
        }
    }

    template <typename T>
    static T read() {
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        if constexpr (sizeof(T) == 1) {
            const u8 byte = rxBuffer[rxReadCounter & (BufferSize - 1)];
            rxReadCounter = rxReadCounter + 1;
            return byte;
        } else {
            return std::bit_cast<T>(readRXSlice<T>());
        }
    }

    template <typename T>
    static bool tryRead(T& out) {
        if (bytesAvailableToRead() < sizeof(T)) {
            return false;
        }
        out = read<T>();
        return true;
    }

    static void sleepForByteWindow() {
        constexpr u32 bitLength = (1000000 + (BaudRate / 2)) / BaudRate; // in microseconds
        Clock::sleepBusy(bitLength * 8);
    }

    [[nodiscard]]
    static u32 bytesAvailableToRead() {
        const u32 numTransfers = DMA<5>::getNumOfDataTransfers();
        const u32 loops = rxDMALoops;
        const u32 readCounter = rxReadCounter;
        u32 bytes = (BufferSize - numTransfers + (BufferSize * loops)) - readCounter;
        if (bytes >= BufferSize) {
            if (numTransfers == BufferSize) {
                // Hardware hasn't fired CTEIF interrupt yet, so we assume that rollover already
                // happened
                bytes += BufferSize;
                return bytes;
            }
            //TODO: Uncomment
            //printf("Missed DMA rollover!\n"); // this shouldn't ever happen. tested at baud rate of
                                              // 460800
        }
        return bytes;
    }

    // for softwareuart compatability
    static void onTimerInterrupt() {}
    static void onEXTIInterrupt() {}
    static void onUSARTInterrupt() {
        auto statusReg = USART_STATR::snapshot();
        auto txEmpty = statusReg.getBit<USART_STATR::TXE>();

        if (txEmpty) {
            ManualGlobalInterruptGuard guard;
            compilerBarrier();
            if (txBuffer.isEmpty()) {
                Ctrl1::setBitsRMW(Ctrl1::TXEmptyInterruptEnable{false});
                isTXIdle = true;
                guard.release();
            } else {
                guard.release(); // flushByte is never called in a reentrant fashion (guarded by
                                 // isTXIdle) so its fine to enable interrupts early here
                flushByte();
            }
        }
    }

    static void onDMAInterrupt() {
        const auto status = RXDMA::getInterruptStatus();
        if (status.isBitSet(RXDMA::Interrupt::CTCIF)) {
            RXDMA::clearInterrupts<RXDMA::Interrupt::CTCIF>();
            rxDMALoops = rxDMALoops + 1;
        }
    }

    static void waitForTC() {
        while (!USART_STATR::getBit<USART_STATR::TC>()){}
    }
private:
    using Ctrl1 = USART_CTLR1;
    using Ctrl3 = USART_CTLR3;
    enum class InterruptFlag { TXEmpty = 1 << USART_STATR::TXE::position };

    static void startTXAndFlushByte() {
        isTXIdle = false;
        Ctrl1::setBitsRMW(Ctrl1::TXEmptyInterruptEnable{true});
        // TXEIE is disabled at this point
        flushByte();
    }

    // flushes a byte from txBuffer into UART
    static void flushByte() { USART_DATAR::setValue(txBuffer.template read<u8>()); }

    template <typename T>
    static std::array<u8, sizeof(T)> readRXSlice() {
        const u32 read = rxReadCounter & (BufferSize - 1);
        rxReadCounter = rxReadCounter + sizeof(T);
        const u32 bytesToEnd = BufferSize - read;
        std::array<u8, sizeof(T)> temp;

        // memcpy to avoid unaligned access
        if (bytesToEnd >= sizeof(T)) {
            std::memcpy(temp.data(), rxBuffer.data() + read, sizeof(T));
        } else {
            std::memcpy(temp.data(), rxBuffer.data() + read, bytesToEnd);
            const u32 left = sizeof(T) - bytesToEnd;
            std::memcpy(temp.data() + bytesToEnd, rxBuffer.data(), left);
        }

        return temp;
    }

    inline static MonotonicRingBuffer<BufferSize, OverflowPolicy::DropNew,
                                      InterruptSafetyPolicy::Disabled, InterruptSafetyPolicy::Disabled>
        txBuffer;
    inline static volatile bool isTXIdle = true;
    inline static volatile u32 rxDMALoops;
    inline static volatile u32 rxReadCounter;

    inline static std::array<u8, BufferSize> rxBuffer;
};

#pragma once
#include "clock.hpp"
#include "dma.hpp"
#include "global_interrupt_guard.hpp"
#include "pin.hpp"
#include "port.hpp"
#include "utils.hpp"
#include <chrono>
// TODO: Slave mode
// TODO: Remapping support?
// TODO: Mode
// TODO: All the other things?
//TODO: u16 mode?
template <
    SPI_CTRL1::BaudRate BaudRate,
    StructuralDuration<std::micro> ChipSelectSetupTime,
    StructuralDuration<std::micro> ChipSelectHoldTime,
    InterruptSafetyPolicy InterruptPolicy>
class HardwareSPI {
public:
    static void setup() {
        // TODO: Slave mode
        Port::PC.setPinsConfig(
            PinConfig(PinMode::Output30MHz, PinCnf::UniversalPushPullOutput, true, Pin::PC_1),            // CS
            PinConfig(PinMode::Output30MHz, PinCnf::AlternativeFunctionPushPullOutput, false, Pin::PC_5), // CLK
            PinConfig(PinMode::Output30MHz, PinCnf::AlternativeFunctionPushPullOutput, false, Pin::PC_6), // MOSI
            PinConfig(PinMode::Input, PinCnf::FloatingInput, false, Pin::PC_7)                            // MISO
        );

        Peripheral<SPI1Peripheral>::enableClock<true>();
        Peripheral<SPI1Peripheral>::reset();

        Ctrl1::setBitsRMW(Ctrl1::MSTR{true}, Ctrl1::BR{BaudRate}, Ctrl1::SSM{true}, Ctrl1::SSI{true});
        Ctrl2::setBitsRMW(Ctrl2::SSOE{true});

        Ctrl1::setBitsRMW(Ctrl1::SPE{true});

        TXDMA::configure(
            DMA_CFGREnums::ChannelPriority::Medium,
            DMA_CFGREnums::MemoryAddressWidth::Bits8,
            DMA_CFGREnums::PeripheralAddressWidth::Bits8,
            true,
            false,
            false,
            DMA_CFGREnums::DataTransferDirection::FromMemory,
            0,
            reinterpret_cast<void*>(SPI_DATAR::Addr),
            nullptr,
            DMA_CFGREnums::InterruptsEnabled::Enabled,
            DMA_CFGREnums::TCIE::Enabled,
            onTXDMAInterrupt
        );

        RXDMA::configure(
            DMA_CFGREnums::ChannelPriority::Medium,
            DMA_CFGREnums::MemoryAddressWidth::Bits8,
            DMA_CFGREnums::PeripheralAddressWidth::Bits8,
            true,
            false,
            false,
            DMA_CFGREnums::DataTransferDirection::FromPeripheral,
            0,
            reinterpret_cast<void*>(SPI_DATAR::Addr),
            nullptr,
            DMA_CFGREnums::InterruptsEnabled::Disabled,
            DMA_CFGREnums::TCIE::Disabled,
            nullptr
        );
        TXDMA::enable();
        RXDMA::enable();
    }

    static void beginTransaction() {
        Port::PC.resetPinsAtomic(Pin::PC_1);
        Clock::sleepBusy(ChipSelectSetupTime.ticks);
    }

    static void endTransaction() {
        waitWhileBusy();
        Port::PC.setPinsAtomic(Pin::PC_1);
        Clock::sleepBusy(ChipSelectHoldTime.ticks);
    }
    // Blocking, two way transfer
    static u8 transfer(const u8 data) {
        auto guard = getInterruptGuard<InterruptPolicy>();
        while (!SPI_STATR::getBits(SPI_STATR::TXE{})) {
            nop();
        }
        SPI_DATAR::setValue(data);

        while (!SPI_STATR::getBits(SPI_STATR::RXNE{})) {
            nop();
        }

        return SPI_DATAR::value();
    }

    enum class SPIOperationStatus {
        Started,
        Busy
    };

    // DMA blocking transfer. Will return Busy if async operation is in flight
    static SPIOperationStatus transfer(const char* src, const char* dst, const u16 size) {
        {
            auto guard = getInterruptGuard<InterruptPolicy>();
            if (isAsyncOperationInFlight) {
                return SPIOperationStatus::Busy;
            }
            waitWhileBusy();
            TXDMA::configureData(const_cast<char*>(src), size);
            RXDMA::configureData(const_cast<char*>(dst), size);
            Ctrl2::setBitsRMW(Ctrl2::TXDMAEN{1}, Ctrl2::RXDMAEN{1});
        }
        // TODO: wait for DMA interrupt (either catch the interrupt and set the software flag OR check the TCIF flag manually.) Probably the
        // same for RX. Also make an async version.
        while (!TXDMA::getInterruptStatus().isBitSet(DMA<3>::Interrupt::CTCIF)) {
            nop();
        }
        TXDMA::clearInterrupts<DMA<3>::Interrupt::CTCIF>();
        waitWhileBusy();
        Ctrl2::setBitsRMW(Ctrl2::TXDMAEN{0}, Ctrl2::RXDMAEN{0});
    }


    using Callback = void (*)();
    static SPIOperationStatus transferAsync(const char* src, const char* dst, const u16 size, const Callback callback) {
        {
            auto guard = getInterruptGuard<InterruptPolicy>();
            if (isAsyncOperationInFlight) {
                return SPIOperationStatus::Busy;
            }
            asyncOperationCallback = callback;
            isAsyncOperationInFlight = true;
            waitWhileBusy();
            TXDMA::configureData(const_cast<char*>(src), size);
            RXDMA::configureData(const_cast<char*>(dst), size);
            Ctrl2::setBitsRMW(Ctrl2::TXDMAEN{1}, Ctrl2::RXDMAEN{1});
        }

        return SPIOperationStatus::Started;
    }


private:
    static inline bool isAsyncOperationInFlight = false;
    static inline Callback asyncOperationCallback = nullptr;
    using Ctrl1 = SPI_CTRL1;
    using Ctrl2 = SPI_CTRL2;
    using TXDMA = DMA<3>;
    using RXDMA = DMA<2>;

    [[ALWAYS_INLINE_ATTR]]
    static void waitWhileBusy() {
        while (SPI_STATR::getBits(SPI_STATR::BSY{})) {
            nop();
        }
    }

    static void onTXDMAInterrupt() {
        const auto statusReg = TXDMA::getInterruptStatus();
        if (statusReg.isBitSet(DMA<3>::Interrupt::CTCIF)) {
            isAsyncOperationInFlight = false;
            TXDMA::clearInterrupts<DMA<3>::Interrupt::CTCIF>();
            waitWhileBusy();
            Ctrl2::setBitsRMW(Ctrl2::TXDMAEN{0}, Ctrl2::RXDMAEN{0});
            asyncOperationCallback();
        }
    }
};
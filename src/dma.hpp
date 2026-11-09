#pragma once
#include "interrupts.hpp"
#include "regs.hpp"
#include "utils.hpp"
#include <limits>
template <u32 Channel>
class DMA {
    static_assert(Channel >= 1 && Channel <= 7, "Invalid DMA Channel index! Max is 7.");
    using CFGREnum = DMA_CFGREnums;

public:
    enum class Interrupt : u8 {
        // Global interrupt flag
        CGIF,
        // Transmission complete
        CTCIF,
        // Transmission halfway
        CHTIF,
        // Transmission error
        CTEIF
    };
    struct InterruptStatus {
        [[nodiscard]]
        u8 isBitSet(Interrupt interrupt) const {
            return (status & (1 << (static_cast<u8>(interrupt) + ((Channel - 1) * 4)))) != 0;
        }

    private:
        friend class DMA;
        InterruptStatus() { status = DMA_INTFR::value(); }
        u32 status;
    };

public:
    using TCIEHandler = void (*)();
    static void configure(CFGREnum::ChannelPriority channelPriority,
                          CFGREnum::MemoryAddressWidth memoryAddressDataWith,
                          CFGREnum::PeripheralAddressWidth peripheralAddressDataWith,
                          bool incrementMemoryAddress, bool incrementPeripheralAddress,
                          bool cyclicMode, CFGREnum::DataTransferDirection dataDirection,
                          u16 numOfDataTransfers, volatile void* peripheralAddress,
                          volatile void* memoryAddress,
                          CFGREnum::InterruptsEnabled interruptsEnabled, CFGREnum::TCIE tcie,
                          TCIEHandler tcieHandler) {

        CFGR::setBitsRMW(
            typename CFGR::TCIE{tcie}, typename CFGR::ChannelPrioritySetting{channelPriority},
            typename CFGR::MemoryAddressWidth{memoryAddressDataWith},
            typename CFGR::PeripheralAddressWidth{peripheralAddressDataWith},
            typename CFGR::MemoryAddressIncrementEnabled{incrementMemoryAddress},
            typename CFGR::PeripheralAddressIncrementEnabled{incrementPeripheralAddress},
            typename CFGR::CyclicModeEnabled{cyclicMode},
            typename CFGR::DataTransferDirection{dataDirection});

        *CNTR::self() = numOfDataTransfers;
        *PADDR::self() = reinterpret_cast<u32>(peripheralAddress);
        *MADDR::self() = reinterpret_cast<u32>(memoryAddress);

        DMA::tcieHandler = tcieHandler;

        if (interruptsEnabled == CFGREnum::InterruptsEnabled::Enabled) {
            Interrupts::enableInterrupt<Bit(PFIC_IENR::DMA_CH1_ENABLE::position + (Channel - 1))>(
                true);
        }
    }

    static void configureData(volatile void* memoryAddress, u16 numOfDataTransfers) {
        *CNTR::self() = numOfDataTransfers;
        *MADDR::self() = reinterpret_cast<u32>(memoryAddress);
    }

    static void enable() { CFGR::setBitsRMW(typename CFGR::Enable{true}); }

    [[nodiscard]]
    static u32 getNumOfDataTransfers() {
        return *CNTR::self();
    }

    [[nodiscard]]
    static InterruptStatus getInterruptStatus() {
        return InterruptStatus{};
    }

    template <Interrupt... Interrupts>
    static void clearInterrupts() {
        // WO0
        u32 val = std::numeric_limits<u32>::max();
        val &=
            ~collapseBits<u32, Bit{(static_cast<u8>(Interrupts) + ((Channel - 1) * 4)), true}...>();
        DMA_INTFCR::setValue(val);
    }

    static void onDMAInterrupt() {
        if (tcieHandler) {
            tcieHandler();
        }
    }

private:
    static constexpr u32 RegisterBaseAddress = 0x40020000;
    // formulas below are taken straight from ch32v003 RM.
    static constexpr u32 ChannelConfigurationBaseAddress =
        RegisterBaseAddress + 0x08 + (Channel - 1) * 20;
    static constexpr u32 ChannelNumberOfDataBaseAddress =
        RegisterBaseAddress + 0x0C + (Channel - 1) * 20;
    static constexpr u32 PeripheralAddressBaseAddress =
        RegisterBaseAddress + 0x10 + (Channel - 1) * 20;
    static constexpr u32 MemoryAddressBaseAddress = RegisterBaseAddress + 0x14 + (Channel - 1) * 20;

    using CFGR = DMA_CFGR<ChannelConfigurationBaseAddress>;
    using CNTR = DMA_CNTR<ChannelNumberOfDataBaseAddress>;
    using PADDR = DMA_PADDR<PeripheralAddressBaseAddress>;
    using MADDR = DMA_MADDR<MemoryAddressBaseAddress>;

    inline static TCIEHandler tcieHandler{};
};

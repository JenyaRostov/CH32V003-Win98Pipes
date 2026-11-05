#pragma once
#include "regs.hpp"
#include "utils.hpp"

class Interrupts {
public:
    template <IsValidBitStruct Bit>
    [[ALWAYS_INLINE_ATTR]]
    static void enableInterrupt(const bool enabled) {
        // TODO: Could be optimized to remove the branch
        if (enabled) {
            PFIC_IENR::setBit(Bit{1});
        } else {
            PFIC_IRER::setBit(Bit{1});
        }
    }

    template <auto Bit>
        requires IsConstructibleValidBitStruct<decltype(Bit)>
    [[ALWAYS_INLINE_ATTR]]
    static void enableInterrupt(const bool enabled) {
        using BitType = decltype(Bit);
        if (enabled) {
            PFIC_IENR::setBit(BitType(Bit.position, true));
        } else {
            PFIC_IRER::setBit(BitType(Bit.position, true));
        }
    }

    template <IsValidBitStruct Bit>
    [[ALWAYS_INLINE_ATTR]] [[nodiscard]]
    static bool isInterruptEnabled() {
        return PFIC_ISR::getBit<Bit>();
    }

    template <IsValidBitStruct Bit>
    [[ALWAYS_INLINE_ATTR]]
    static void clearPendingPFIC() {
        PFIC_IPRR::setBit<Bit>();
    }

    template <u8 PinIndex>
    [[ALWAYS_INLINE_ATTR]]
    static void clearFlagEXTI() {
        //TODO: Move to Port, same to enableEXTI?
        EXTI_INTFR::setBitDirect<PinIndex>();
    }
    template <bool Enabled>
    [[ALWAYS_INLINE_ATTR]]
    static void enableEXTI() {
        if constexpr (Enabled) {
            PFIC_IENR::setBit<PFIC_IENR::EXTI_ENABLE>();
        } else {
            PFIC_IRER::setBit<PFIC_IRER::EXTI_DISABLE>();
        }
    }
};

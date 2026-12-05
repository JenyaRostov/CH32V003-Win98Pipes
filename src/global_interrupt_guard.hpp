#pragma once
#include "utils.hpp"
// Scope that disables global interrupts (if they are enabled) and restores previous state on destruction
class GlobalInterruptGuard {
public:
    GlobalInterruptGuard() {
#ifndef SIMULATOR
        interruptsWereEnabled = __isenabled_irq();
        compilerBarrier(); // to prevent reorderings especially during inlining
        if (interruptsWereEnabled) {
            __disable_irq();
        }
        compilerBarrier();
#endif
    }

    ~GlobalInterruptGuard() {
#ifndef SIMULATOR
        compilerBarrier();
        if (interruptsWereEnabled) {
            __enable_irq();
        }
        compilerBarrier();
#endif
    }
    GlobalInterruptGuard(const GlobalInterruptGuard& other) = delete;
    GlobalInterruptGuard(GlobalInterruptGuard&& other) = delete;
    GlobalInterruptGuard& operator=(const GlobalInterruptGuard& other) = delete;
    GlobalInterruptGuard& operator=(GlobalInterruptGuard&& other) = delete;

private:
    bool interruptsWereEnabled;
};

class ManualGlobalInterruptGuard {
public:
    ManualGlobalInterruptGuard() {
#ifndef SIMULATOR
        interruptsWereEnabled = __isenabled_irq();
        compilerBarrier(); // to prevent reorderings especially during inlining
        if (interruptsWereEnabled) {
            __disable_irq();
        }
        compilerBarrier();
#endif
    }

    void release() {
#ifndef SIMULATOR
        compilerBarrier();
        if (interruptsWereEnabled) {
            __enable_irq();
        }
        compilerBarrier();
#endif
    }
    ManualGlobalInterruptGuard(const ManualGlobalInterruptGuard& other) = delete;
    ManualGlobalInterruptGuard(ManualGlobalInterruptGuard&& other) = delete;
    ManualGlobalInterruptGuard& operator=(const ManualGlobalInterruptGuard& other) = delete;
    ManualGlobalInterruptGuard& operator=(ManualGlobalInterruptGuard&& other) = delete;

private:
    bool interruptsWereEnabled;
};

enum class InterruptSafetyPolicy { Disabled, InterruptGuard };

template <InterruptSafetyPolicy Policy>
static constexpr auto getInterruptGuard() {
    class Empty {};
    return []() {
        if constexpr (Policy == InterruptSafetyPolicy::InterruptGuard) {
            return GlobalInterruptGuard{};
        } else {
            return Empty{};
        }
    }();
}
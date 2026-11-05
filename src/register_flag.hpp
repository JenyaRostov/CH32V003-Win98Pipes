#pragma once
#include <limits>
#include <concepts>
#include "ch32fun.h"
#include "utils.hpp"

template <typename Register>
concept IsValidDirectAndSelfRegisterType = requires {
    Register::setBitsDirect();
    Register::self;
    Register::value();
};

enum class RegisterClearOperation { W0C, W1C };
template <IsValidDirectAndSelfRegisterType Register, typename EnumOrBitIndex, typename Storage,
          RegisterClearOperation ClearOperation>
    requires std::unsigned_integral<Storage>
class RegisterFlag {
public:
    RegisterFlag() : registerValue(Register::value()) {
        if constexpr (ClearOperation == RegisterClearOperation::W0C) {
            // inverse mask from W1C basically. flags that we want to clear are written as 0
            currentFlags = std::numeric_limits<Storage>::max();
        } else {
            currentFlags = 0;
        }
    }

    ~RegisterFlag() {
        *Register::self() = currentFlags;
    }

    RegisterFlag(const RegisterFlag&) = delete;
    RegisterFlag(RegisterFlag&&) = delete;
    RegisterFlag& operator=(const RegisterFlag&) = delete;
    RegisterFlag& operator=(RegisterFlag&&) = delete;

    template <EnumOrBitIndex Flag>
    [[ALWAYS_INLINE_ATTR]]
    bool checkAndClear() {
        const Storage mask = static_cast<Storage>(1) << static_cast<u8>(Flag);
        const bool isSet = (registerValue & mask) != 0;

        if (isSet) {
            if constexpr (ClearOperation == RegisterClearOperation::W0C) {
                currentFlags &= ~mask;
            } else {
                currentFlags |= mask;
            }
        }
        return isSet;
    }

private:
    Storage registerValue;
    Storage currentFlags;
};
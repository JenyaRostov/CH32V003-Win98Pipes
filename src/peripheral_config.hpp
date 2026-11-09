#pragma once
#include "software_spi.hpp"
#include "hardware_spi.hpp"
//using SPI = SoftwareSPI<Pin::PC_5, Pin::PC_6, Pin::PC_7, Pin::PC_1, 4800, std::chrono::microseconds(50), std::chrono::microseconds(50), InterruptSafetyPolicy::InterruptGuard>;
using SPI = HardwareSPI<SPI_CTRL1::BaudRate::HLCKDIV256, std::chrono::microseconds(50), std::chrono::microseconds(50), InterruptSafetyPolicy::InterruptGuard>;

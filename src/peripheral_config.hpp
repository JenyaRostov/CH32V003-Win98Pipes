#pragma once
#include "hardware_spi.hpp"
#include "software_spi.hpp"
#include "st7735s.hpp"
// using SPI = SoftwareSPI<Pin::PC_5, Pin::PC_6, Pin::PC_7, Pin::PC_1, 4800, std::chrono::microseconds(50), std::chrono::microseconds(50),
// InterruptSafetyPolicy::InterruptGuard>;
struct PeripheralConfig {
    //using UART = HardwareUART<Pin::PD_6, Pin::PD_5, 64, 460800>;
    using SPI = HardwareSPI<SPI_CTRL1::BaudRate::HLCKDIV256, std::chrono::microseconds(50), std::chrono::microseconds(50), InterruptSafetyPolicy::Disabled>;
    using ST7735 = ST7735S<SPI, Pin::PC_7, Pin::PC_2, 160, 128>;
};

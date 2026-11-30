#pragma once
#include "hardware_spi.hpp"
#include "software_spi.hpp"
#include "vec.hpp"
#include "clock.hpp"
#include "renderer.hpp"

template <typename SPI>
concept SPIType = requires(std::remove_cvref_t<SPI> s) { []<auto... Args>(const HardwareSPI<Args...>&) {}(s); } ||
                  requires(std::remove_cvref_t<SPI> s) { []<auto... Args>(const SoftwareSPI<Args...>&) {}(s); };
template <typename SPI, Pin DCPin, Pin RSTPin, u16 Width, u16 Height>
class ST7735S {
    using SIVec2 = IVec2<u8>; //screen ivec2
    static_assert(SPIType<SPI>, "Please use HardwareSPI or SoftwareSPI as template argument.");

public:
    static void setup() {
        //TODO: Set configs to DCPin and RSTPin
        kRSTPort.resetPinsAtomic(RSTPin);
        Clock::sleepBusyMs(100);
        kRSTPort.setPinsAtomic(RSTPin);
        Clock::sleepBusyMs(200);

        sendCommand(0x01);
        Clock::sleepBusyMs(120);

        sendCommand(0x11);
        Clock::sleepBusyMs(120);

        sendCommand(0xB1, 0x01, 0x2C, 0x2D);
        Clock::sleepBusyMs(40);

        sendCommand(0xB4, 0x07);
        Clock::sleepBusyMs(40);

        // Power Control 1 (0xC0):
        sendCommand(0xC0, 0xA2, 0x02, 0x84);
        Clock::sleepBusyMs(40);

        // Power Control 2 (0xC1):
        sendCommand(0xC1, 0xC5);
        Clock::sleepBusyMs(40);

        // Power Control 3 (0xC2):
        sendCommand(0xC2, 0x24, 0x00);
        Clock::sleepBusyMs(40);

        // VCOM Control 1 (0xC5):

        sendCommand(0xC5, 0x22);
        Clock::sleepBusyMs(40);

        sendCommand(0x3A, 0x05);
        Clock::sleepBusyMs(40);


        sendCommand(0x36, 0xC0);
        Clock::sleepBusyMs(40);

        fill(0);
        sendCommand(0x26, 0x04);
        Clock::sleepBusyMs(40);

        sendCommand(0x20);
        sendCommand(0x29);//enable
        Clock::sleepBusyMs(200);
    }

    //fills the entire screen with a color
    static void fill(const u16 color) {
        setWindow(SIVec2::fromInts(0, 0), SIVec2::fromInts(Width - 1, Height - 1));
        sendCommand<false>(0x2C); //keep SPI transaction open
        setData<true>();

        for (u32 i = 0; i < Width * Height; ++i) {
            SPI::transfer(color >> 8);
            SPI::transfer(color & 0xFF);
        }

        SPI::endTransaction();
    }
    static void setWindow(SIVec2 p1, SIVec2 p2) {
        if (p1.x > p2.x) {
            std::swap(p1.x, p2.x);
        }
        // CASET
        sendCommand(
            0x2A,
            p1.x >> 8,
            p1.x & 0xFF,
            p2.x >> 8,
            p2.x & 0xFF
        );
        // RASET
        sendCommand(
            0x2B,
            p1.y >> 8,
            p1.y & 0xFF,
            p2.y >> 8,
            p2.y & 0xFF
        );
    }

private:
    static constexpr auto kDCPort = Port::fromPin<DCPin>();
    static constexpr auto kRSTPort = Port::fromPin<RSTPin>();

    template <bool DataEnabled>
    static void setData() {
        if constexpr (DataEnabled) {
            kDCPort.setPinsAtomic(DCPin);
        } else {
            kDCPort.resetPinsAtomic(DCPin);
        }
    }
    template <bool EndTransaction = true, std::convertible_to<u8>... Args>
    static void sendCommand(const u8 command, const Args... data) {
        constexpr size_t size = sizeof...(Args);
        const std::array<u8, size> arr{static_cast<u8>(data)...};

        setData<false>(); // Command
        SPI::beginTransaction();
        SPI::transfer(command);
        if constexpr (size > 0) {
            setData<true>(); // Data
            for (auto dataByte : arr) {
                SPI::transfer(dataByte);
            }
        }
        if constexpr  (EndTransaction) {
            SPI::endTransaction();
        }
    }
};
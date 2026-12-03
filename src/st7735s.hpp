#pragma once
#include "clock.hpp"
#include "hardware_spi.hpp"
#include "renderer.hpp"
#include "software_spi.hpp"
#include "vec.hpp"

template <typename SPI>
concept SPIType = requires(std::remove_cvref_t<SPI> s) { []<auto... Args>(const HardwareSPI<Args...>&) {}(s); } ||
                  requires(std::remove_cvref_t<SPI> s) { []<auto... Args>(const SoftwareSPI<Args...>&) {}(s); };
template <typename SPI, Pin DCPin, Pin RSTPin, u16 Width, u16 Height>
class ST7735S {
    using SIVec2 = IVec2<u8>; //screen ivec2
    static_assert(SPIType<SPI>, "Please use HardwareSPI or SoftwareSPI as template argument.");

public:
    static void setup() {
        GlobalInterruptGuard guard;
        //TODO: Set configs to DCPin and RSTPin
        kRSTPort.resetPinsAtomic(RSTPin);
        Clock::sleepBusyMs(100);
        kRSTPort.setPinsAtomic(RSTPin);
        Clock::sleepBusyMs(200);

        sendCommand(0x01);
        Clock::sleepBusyMs(120);

        sendCommand(0x11);
        Clock::sleepBusyMs(120);

        //sendCommand(0xB1, 0x01, 0x2C, 0x2D);
        sendCommand<true, 0x01, 0x2C, 0x2D>(0xB1);
        Clock::sleepBusyMs(40);

        sendCommand<true, 0x07>(0xB4);
        Clock::sleepBusyMs(40);

        // Power Control 1 (0xC0):
        //sendCommand(0xC0, 0xA2, 0x02, 0x84);
        sendCommand<true, 0xA2, 0x02, 0x84>(0xC0);
        Clock::sleepBusyMs(40);

        // Power Control 2 (0xC1):
        sendCommand<true, 0xC5>(0xC1);
        Clock::sleepBusyMs(40);

        // Power Control 3 (0xC2):
        //sendCommand(0xC2, 0x24, 0x00);
        sendCommand<true,  0x24, 0x00> (0xC2);
        Clock::sleepBusyMs(40);

        // VCOM Control 1 (0xC5):

        sendCommand<true, 0x22>(0xC5);
        Clock::sleepBusyMs(40);

        sendCommand<true, 0x05>(0x3A);
        Clock::sleepBusyMs(40);


        //sendCommand<true, 0xC0>(0x36);
        //MADCTL (orientation)
        //sendCommand<true, 0xA0>(0x36);
        sendCommand<true, 0x60>(0x36);
        Clock::sleepBusyMs(40);

        fill(0);
        sendCommand<true, 0x04>(0x26);
        Clock::sleepBusyMs(40);

        sendCommand(0x20);
        sendCommand(0x29);//enable
        Clock::sleepBusyMs(200);
    }

    //fills the entire screen with a color
    static void fill(const u16 color) {
        setWindow(0, 0, Width - 1, Height - 1);
        sendCommand<false>(0x2C); //keep SPI transaction open
        setData<true>();

        for (u32 i = 0; i < Width * Height; ++i) {
            SPI::transfer(color >> 8);
            SPI::transfer(color & 0xFF);
        }

        SPI::endTransaction();
    }

    static void drawLine(u32 x, u32 y, u16* line, u32 length) {
        setWindow(x, y, x + length - 1, y);
        sendCommand<false>(0x2C); //keep SPI transaction open
        setData<true>();

        for (u32 i = 0; i < length; ++i) {
            SPI::transfer(line[i] >> 8);
            SPI::transfer(line[i] & 0xFF);
        }

        SPI::endTransaction();
    }
    //This function treats all coordinates as inclusive
    static void beginStream(const u32 x1, const u32 y1, const u32 x2, const u32 y2) {
        setWindow(x1, y1, x2, y2);
        sendCommand<false>(0x2C); //keep SPI transaction open
        setData<true>();
    }

    static void writeStream(const u16* pixels, const u32 count) {
        for (u32 i = 0; i < count; ++i) {
            SPI::transfer(pixels[i] >> 8);
            SPI::transfer(pixels[i] & 0xFF);
        }
    }

    static void endStream() {
        SPI::endTransaction();
    }

    //This function treats all coordinates as inclusive
    [[NO_INLINE_ATTR]]
    static void setWindow(u32 x1, const u32 y1, u32 x2, const u32 y2) {
        if (x1 > x2) {
            std::swap(x1, x2);
        }
        // CASET
        sendCommand(
            0x2A,
            x1 >> 8,
            x1 & 0xFF,
            x2 >> 8,
            x2 & 0xFF
        );
        // RASET
        sendCommand(
            0x2B,
            y1 >> 8,
            y1 & 0xFF,
            y2 >> 8,
            y2 & 0xFF
        );
    }
    [[NO_INLINE_ATTR]]
    static void setWindow(const SIVec2 p1, const SIVec2 p2) {
        setWindow(p1.x, p1.y, p2.x, p2.y);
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

    /*template <bool EndTransaction = true, std::convertible_to<u8>... Args>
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
    }*/
    template <bool EndTransaction = true>

    static void sendCommandImpl(const u8 command, const u8* data, const size_t size) {
        setData<false>(); // Command
        SPI::beginTransaction();
        SPI::transfer(command);

        if (size > 0) {
            setData<true>(); // Data
            for (size_t i = 0; i < size; ++i) {
                SPI::transfer(data[i]);
            }
        }

        if constexpr (EndTransaction) {
            SPI::endTransaction();
        }
    }

    template <bool EndTransaction = true, u8... Data>
    [[gnu::always_inline]]
    static void sendCommand(const u8 command) {
        if constexpr (sizeof...(Data) == 0) {
            sendCommandImpl<EndTransaction>(command, nullptr, 0);
        } else {
            static constexpr u8 rodata[sizeof...(Data)]{Data...};
            sendCommandImpl<EndTransaction>(command, rodata, sizeof...(Data));
        }
    }

    template <bool EndTransaction = true, std::convertible_to<u8>... Args>
        requires (sizeof...(Args) > 0)
    [[ALWAYS_INLINE_ATTR]]
    static void sendCommand(const u8 command, const Args... data) {
        const u8 buf[sizeof...(Args)]{static_cast<u8>(data)...};
        sendCommandImpl<EndTransaction>(command, buf, sizeof...(Args));
    }
};
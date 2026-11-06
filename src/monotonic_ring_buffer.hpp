#pragma once
#include "ch32fun.h"
#include "global_interrupt_guard.hpp"
#include <array>
#include <atomic>
#include <bit>
#include <cstring>
enum class OverflowPolicy { OverwriteOld, DropNew };
enum class ThreadSafetyPolicy { Disabled, InterruptGuard };
template <u32 BufferSize, OverflowPolicy OverflowPolicy, ThreadSafetyPolicy WriteThreadSafetyPolicy,
          ThreadSafetyPolicy ReadThreadSafetyPolicy>
class MonotonicRingBuffer {
public:
    static_assert(std::has_single_bit(BufferSize), "Size must be a power of 2");
    // Returns true if write was successful, false otherwise. Only relevant if OverflowPolicy is
    // DropNew
    template <typename T>
    bool write(const T& data) {
        assertTypeFits<T>();
        const auto guard = getGuard<WriteThreadSafetyPolicy>();
        auto ptr = reinterpret_cast<const char*>(&data);
        const u32 write = writePtr.load(std::memory_order::relaxed);
        if constexpr (OverflowPolicy == OverflowPolicy::DropNew) {
            if (BufferSize - (write - readPtr.load(std::memory_order::relaxed)) < sizeof(T)) {
                return false;
            }
        }
        for (u32 i = 0; i < sizeof(T); i++) {
            buffer[bufferIndex(write + i)] = ptr[i];
        }

        if constexpr (WriteThreadSafetyPolicy == ThreadSafetyPolicy::Disabled) {
            std::atomic_signal_fence(std::memory_order::release);
        }
        writePtr.store(write + sizeof(T), std::memory_order::relaxed);
        return true;
    }

    template <size_t Size>
    bool write(const char* data) {
        static_assert(Size <= BufferSize, "Can not exceed buffer size!");
        const auto guard = getGuard<WriteThreadSafetyPolicy>();
        const u32 write = writePtr.load(std::memory_order::relaxed);
        if constexpr (OverflowPolicy == OverflowPolicy::DropNew) {
            if (BufferSize - (write - readPtr.load(std::memory_order::relaxed)) < Size) {
                return false;
            }
        }
        for (u32 i = 0; i < Size; i++) {
            buffer[bufferIndex(write + i)] = data[i];
        }

        if constexpr (WriteThreadSafetyPolicy == ThreadSafetyPolicy::Disabled) {
            std::atomic_signal_fence(std::memory_order::release);
        }
        writePtr.store(write + Size, std::memory_order::relaxed);
        return true;
    }

    template <typename T>
    T read() {
        assertTypeFits<T>();
        const auto guard = getGuard<ReadThreadSafetyPolicy>();
        u32 read = readPtr.load(std::memory_order::relaxed);
        if constexpr (OverflowPolicy == OverflowPolicy::OverwriteOld) {
            // pointer can be behind
            const u32 behind = writePtr.load(std::memory_order::relaxed) - read;
            if (behind > BufferSize) {
                read += behind - BufferSize;
            }
        }
        if constexpr (sizeof(T) == 1) {
            const u8 byte = buffer[bufferIndex(read)];
            std::atomic_signal_fence(std::memory_order::release);
            readPtr.store(read + 1, std::memory_order::relaxed);
            return byte;
        } else {
            return std::bit_cast<T>(readRXSlice<T>());
        }
    }

    template <typename T>
    bool tryRead(T& out) {
        assertTypeFits<T>();
        const auto guard = getGuard<ReadThreadSafetyPolicy>();
        if (bytesAvailableToRead() < sizeof(T)) {
            return false;
        }
        out = read<T>();
        return true;
    }

    u32 bytesAvailableToRead() {
        u32 read = readPtr.load(std::memory_order::relaxed);
        if constexpr (OverflowPolicy == OverflowPolicy::OverwriteOld) {
            const u32 write = readPtr.load(std::memory_order::relaxed);
            const u32 behind = write - read;
            if (behind > BufferSize) {
                read += behind - BufferSize;
            }
            readPtr.store(read, std::memory_order::relaxed);
        }
        const u32 write = writePtr.load(std::memory_order::relaxed);
        return writePtr.load(std::memory_order::relaxed) - read;
    }

    bool isEmpty() const {
        return readPtr.load(std::memory_order::relaxed) == writePtr.load(std::memory_order::relaxed);
    }
private:
    class Empty {};
    static constexpr u32 bufferIndex(const u32 ptr) {
        // TODO: to support non-power of 2 sizes manual pointer wrapping must be implemented
        return ptr & (BufferSize - 1);
    }

    template <typename T>
    static constexpr void assertTypeFits() {
        static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
        static_assert(sizeof(T) <= BufferSize, "Type size exceeds buffer capacity");
    }

    template <ThreadSafetyPolicy Policy>
    static constexpr auto getGuard() {
        return []() {
            if constexpr (Policy == ThreadSafetyPolicy::InterruptGuard) {
                return GlobalInterruptGuard{};
            } else {
                return Empty{};
            }
        }();
    }

    template <typename T>
    std::array<u8, sizeof(T)> readRXSlice() {
        assertTypeFits<T>();
        const auto guard = getGuard<ReadThreadSafetyPolicy>();

        const u32 read = readPtr.load(std::memory_order::relaxed);
        const u32 readIndex = bufferIndex(read);

        const u32 bytesToEnd = BufferSize - readIndex;
        std::array<u8, sizeof(T)> temp;

        // memcpy to avoid unaligned access
        if (bytesToEnd >= sizeof(T)) {
            std::memcpy(temp.data(), buffer.data() + readIndex, sizeof(T));
        } else {
            std::memcpy(temp.data(), buffer.data() + readIndex, bytesToEnd);
            const u32 left = sizeof(T) - bytesToEnd;
            std::memcpy(temp.data() + bytesToEnd, buffer.data(), left);
        }

        std::atomic_signal_fence(std::memory_order::release);
        readPtr.store(read + sizeof(T), std::memory_order::relaxed);

        return temp;
    }

    volatile std::atomic<u32> writePtr{};
    volatile std::atomic<u32> readPtr{};
    std::array<u8, BufferSize> buffer;
};

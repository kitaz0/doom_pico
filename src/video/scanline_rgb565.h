#pragma once
#include <atomic>
#include <cstdint>
#include <span>
namespace PicoFrontend {
// 320x240 source -> 640x480 scanout. Each word repeats one source pixel twice.
// Core 0 writes through atomic_ref; core 1 reads through the same mechanism.
inline void expandRgb565Line(std::span<uint16_t> source, unsigned outputRow,
                             std::span<uint32_t> destination) {
    const unsigned offset = (outputRow / 2) * 320;
    for (unsigned x = 0; x < 320; ++x) {
        const uint32_t pixel =
            std::atomic_ref<uint16_t>(source[offset + x]).load(std::memory_order_relaxed);
        destination[x] = pixel | (pixel << 16);
    }
}
static_assert(std::atomic_ref<uint16_t>::is_always_lock_free);
} // namespace PicoFrontend

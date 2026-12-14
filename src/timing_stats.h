#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace DoomBoard {
enum class Work : size_t { Engine, Input, Framebuffer, Wait, OtherPort, Count };
constexpr size_t workCount = static_cast<size_t>(Work::Count);

// Core 0 only. Switching categories accounts elapsed time exclusively, so input
// polling inside a sleep or framebuffer callback is never counted twice.
struct TickTiming {
    std::array<uint64_t, workCount> elapsed{};
    Work current = Work::Engine;
    uint64_t last = 0;
    bool active = false;

    void begin(uint64_t now) {
        elapsed.fill(0);
        current = Work::Engine;
        last = now;
        active = true;
    }
    Work enter(Work next, uint64_t now) {
        const Work previous = current;
        if (active) {
            elapsed[static_cast<size_t>(current)] += now - last;
            last = now;
            current = next;
        }
        return previous;
    }
    void finish(uint64_t now) {
        enter(Work::Engine, now);
        active = false;
    }
};

struct TimingWindow {
    std::array<uint64_t, workCount> sum{}, maximum{};
    uint64_t total = 0, totalMaximum = 0;
    unsigned ticks = 0;
    void add(const TickTiming& tick) {
        uint64_t duration = 0;
        for (size_t i = 0; i < workCount; ++i) {
            sum[i] += tick.elapsed[i];
            maximum[i] = std::max(maximum[i], tick.elapsed[i]);
            duration += tick.elapsed[i];
        }
        total += duration;
        totalMaximum = std::max(totalMaximum, duration);
        ++ticks;
    }
};
} // namespace DoomBoard

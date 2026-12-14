#pragma once
#include "pico/stdlib.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <malloc.h>

extern "C" {
extern char __bss_start__, __bss_end__, __data_start__, __data_end__;
extern char __flash_binary_start, __flash_binary_end;
}
namespace PicoFrontend {
// Single producer on core 0. Reporting uses actual elapsed time, not an assumed 5 s.
struct RuntimeStats {
    uint64_t since = time_us_64(), previous = 0, intervalSum = 0, intervalMax = 0;
    uint64_t workSum = 0, workMax = 0;
    unsigned frames = 0, intervals = 0;
    void frame(uint64_t now, uint64_t workUs) {
        if (previous) {
            const auto dt = now - previous;
            intervalSum += dt;
            intervalMax = std::max(intervalMax, dt);
            ++intervals;
        }
        previous = now;
        ++frames;
        workSum += workUs;
        workMax = std::max(workMax, workUs);
    }
    bool due(uint64_t now) const {
        return now - since >= 5000000;
    }
    void report(const char* name, uint64_t now) {
        std::printf("[%s] %.2f game FPS; frame interval avg/max %.2f/%.2f ms; measured work "
                    "avg/max %.2f/%.2f ms\n",
                    name, frames * 1000000.0 / (now - since),
                    intervals ? intervalSum / (1000.0 * intervals) : 0.0, intervalMax / 1000.0,
                    frames ? workSum / (1000.0 * frames) : 0.0, workMax / 1000.0);
        since = now;
        frames = intervals = 0;
        intervalSum = intervalMax = workSum = workMax = 0;
    }
};
inline void reportInternalMemory() {
    const auto heap = mallinfo();
    static size_t sampledPeak = 0;
    sampledPeak = std::max(sampledPeak, size_t(heap.uordblks));
    std::printf("[RAM bytes] .data=%u .bss=%u; libc heap allocated=%u sampled peak=%u; arena "
                "free=%u (excludes unclaimed RAM/stacks)\n",
                unsigned(uintptr_t(&__data_end__) - uintptr_t(&__data_start__)),
                unsigned(uintptr_t(&__bss_end__) - uintptr_t(&__bss_start__)),
                unsigned(heap.uordblks), unsigned(sampledPeak), unsigned(heap.fordblks));
    std::printf("[flash bytes] firmware image=%u\n",
                unsigned(uintptr_t(&__flash_binary_end) - uintptr_t(&__flash_binary_start)));
}
} // namespace PicoFrontend

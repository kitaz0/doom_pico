#include "board.h"
#include "button_input.h"
#include "color.h"
#include "psram.h"
#include "video.h"
#include "runtime_stats.h"
#include "timing_stats.h"
#include "pico/stdlib.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
extern "C" {
#include "doomgeneric.h"
#include "doomkeys.h"
#include "z_zone.h"
extern int menuactive;
}
namespace {
constexpr std::array<unsigned, 3> pins{31, 32, 39};
struct Event {
    unsigned char key;
    bool pressed;
};
std::array<Event, 64> events;
unsigned head = 0, tail = 0;
std::array<bool, 256> desired{}, previous{};
std::array<uint64_t, 256> serialUntil{};
DoomBoard::ButtonInput buttons;
uint64_t clockOrigin = 0;
DoomBoard::TickTiming tickTiming;
DoomBoard::TimingWindow timingWindow;
PicoFrontend::RuntimeStats frameStats;

class TimedWork {
  public:
    explicit TimedWork(DoomBoard::Work category)
        : previous(tickTiming.enter(category, time_us_64())) {}
    ~TimedWork() {
        tickTiming.enter(previous, time_us_64());
    }
    TimedWork(const TimedWork&) = delete;
    TimedWork& operator=(const TimedWork&) = delete;

  private:
    DoomBoard::Work previous;
};
void queue(unsigned char key, bool pressed) {
    unsigned next = (tail + 1) % events.size();
    if (next == head)
        return;
    events[tail] = {key, pressed};
    tail = next;
}
void pollInput() {
    const TimedWork timing(DoomBoard::Work::Input);
    const uint64_t now = time_us_64();
    uint8_t raw = 0;
    for (unsigned i = 0; i < pins.size(); ++i)
        if (!gpio_get(pins[i]))
            raw |= uint8_t(1u << i);
    const uint8_t oldButtons = buttons.buttons();
    const unsigned char hardwareKey = buttons.update(raw, now, menuactive != 0);
    if (oldButtons != buttons.buttons())
        std::printf("Doom buttons GPIO31/32/39 mask=%u menu=%d key=%u\n",
                    unsigned(buttons.buttons()), menuactive, unsigned(hardwareKey));
    desired.fill(false);
    if (hardwareKey)
        desired[hardwareKey] = true;
    for (int i = 0; i < 32; ++i) {
        int ch = getchar_timeout_us(0);
        if (ch == PICO_ERROR_TIMEOUT)
            break;
        unsigned char key = 0;
        switch (ch) {
        case 'w':
            key = KEY_UPARROW;
            break;
        case 's':
            key = KEY_DOWNARROW;
            break;
        case 'a':
            key = KEY_LEFTARROW;
            break;
        case 'd':
            key = KEY_RIGHTARROW;
            break;
        case ' ':
            key = KEY_FIRE;
            break;
        case 'e':
            key = KEY_USE;
            break;
        case 'g':
            key = KEY_F11;
            break;
        case '\r':
        case '\n':
            key = KEY_ENTER;
            break;
        case 'q':
            key = KEY_ESCAPE;
            break;
        default:
            if (ch >= '1' && ch <= '7')
                key = (unsigned char)ch;
            break;
        }
        if (key)
            serialUntil[key] = now + 200000;
    }
    for (unsigned key = 0; key < 256; ++key) {
        desired[key] = desired[key] || now < serialUntil[key];
        if (desired[key] != previous[key]) {
            queue((unsigned char)key, desired[key]);
            previous[key] = desired[key];
        }
    }
}
} // namespace
extern "C" void board_fatal(const char* message) {
    std::printf("DOOM STOPPED: %s\n", message);
    while (true) {
        std::printf("%s\n", message);
        sleep_ms(3000);
    }
}
extern "C" void DG_Init() {
    clockOrigin = time_us_64();
}
extern "C" void DG_SleepMs(uint32_t ms) {
    const TimedWork timing(DoomBoard::Work::Wait);
    const uint64_t end = time_us_64() + uint64_t(ms) * 1000;
    do {
        pollInput();
        sleep_us(1000);
    } while (time_us_64() < end);
}
extern "C" uint32_t DG_GetTicksMs() {
    const TimedWork timing(DoomBoard::Work::OtherPort);
    return uint32_t((time_us_64() - clockOrigin) / 1000);
}
extern "C" int DG_GetKey(int* pressed, unsigned char* key) {
    const TimedWork timing(DoomBoard::Work::Input);
    if (head == tail)
        pollInput();
    if (head == tail)
        return 0;
    *key = events[head].key;
    *pressed = events[head].pressed;
    head = (head + 1) % events.size();
    return 1;
}
extern "C" void DG_SetWindowTitle(const char* title) {
    std::printf("DOOM: %s\n", title);
}
extern "C" void DG_DrawFrame() {
    pollInput();
    const TimedWork timing(DoomBoard::Work::Framebuffer);
    auto frame = PicoFrontend::videoFramebufferRgb565();
    // Store native 320x200 pixels within 320x240. Core 1 doubles each axis.
    for (unsigned y = 0; y < 200; ++y)
        for (unsigned x = 0; x < 320; ++x)
            std::atomic_ref<uint16_t>(frame[(20 + y) * 320 + x])
                .store(DoomBoard::toRgb565(DG_ScreenBuffer[y * 320 + x]),
                       std::memory_order_relaxed);
    frameStats.frame(time_us_64(), 0);
}
namespace {
void reportStats(uint64_t now) {
    if (!frameStats.due(now))
        return;
    const double divisor = timingWindow.ticks ? 1000.0 * timingWindow.ticks : 1.0;
    std::printf("[Doom] %.2f game FPS; frame interval avg/max %.2f/%.2f ms; engine iterations=%u "
                "submitted frames=%u\n",
                frameStats.frames * 1000000.0 / (now - frameStats.since),
                frameStats.intervals ? frameStats.intervalSum / (1000.0 * frameStats.intervals)
                                     : 0.0,
                frameStats.intervalMax / 1000.0, timingWindow.ticks, frameStats.frames);
    std::printf("[Doom timing] per engine iteration avg/max ms; total=%.2f/%.2f\n",
                timingWindow.total / divisor, timingWindow.totalMaximum / 1000.0);
    constexpr std::array<const char*, DoomBoard::workCount> names{
        "engine", "port input", "port framebuffer", "waiting", "port other"};
    for (size_t i = 0; i < names.size(); ++i)
        std::printf("  %s=%.2f/%.2f ms\n", names[i], timingWindow.sum[i] / divisor,
                    timingWindow.maximum[i] / 1000.0);
    PicoFrontend::reportInternalMemory();
    const auto heap = doom_heap_stats();
    std::printf("[PSRAM bytes] zone reserved=%u, non-reclaimable=%u; free+purgeable cache=%u\n",
                unsigned(DOOM_ZONE_BYTES), unsigned(Z_ZoneSize() - Z_FreeMemory()),
                unsigned(Z_FreeMemory()));
    std::printf("[PSRAM heap bytes] capacity=%u allocated=%u peak=%u free=%u largest free=%u "
                "(metadata excluded from allocated/free)\n",
                unsigned(heap.capacity), unsigned(heap.allocated), unsigned(heap.peak),
                unsigned(heap.free_bytes), unsigned(heap.largest_free));
    std::printf("[breakdown bytes] scanout framebuffer=%u (in .bss); Doom screen=%u (in PSRAM "
                "heap); WAD flash=%u (separate from firmware)\n",
                unsigned(PicoFrontend::videoFramebufferRgb565().size_bytes()),
                unsigned(320 * 200 * sizeof(*DG_ScreenBuffer)), unsigned(doom_wad_size()));
    timingWindow = {};
    frameStats.since = now;
    frameStats.frames = frameStats.intervals = 0;
    frameStats.intervalSum = frameStats.intervalMax = 0;
    // Keep previous frame timestamp: intervals crossing report boundaries matter.
}
} // namespace

int main() {
    stdio_init_all();
    // USB diagnostics remain available, including on failure. No terminal is required.
    sleep_ms(1000);
    std::printf("Doom RP2350: testing PSRAM before starting video/core 1\n");
    const size_t bytes = psram_init(PSRAM_CS_PIN);
    if (bytes < 8 * 1024 * 1024)
        board_fatal("Expected 8 MiB PSRAM; detection failed or capacity differs");
    volatile uint32_t* ram = (volatile uint32_t*)PSRAM_BASE_UNCACHED;
    const uint64_t start = time_us_64();
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (size_t i = 0; i < bytes / 4; ++i)
            ram[i] = uint32_t(i) ^ (pass ? 0x5aa5a55a : 0xa55a5aa5);
        for (size_t i = 0; i < bytes / 4; ++i)
            if (ram[i] != (uint32_t(i) ^ (pass ? 0x5aa5a55a : 0xa55a5aa5)))
                board_fatal("PSRAM pattern verification failed");
    }
    std::printf("PSRAM: %u bytes, two full write/read passes in %llu us\n", unsigned(bytes),
                time_us_64() - start);
    doom_heap_init((void*)(PSRAM_BASE + DOOM_ZONE_BYTES), bytes - DOOM_ZONE_BYTES);
    for (unsigned pin : pins) {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_pull_up(pin);
    }
    auto pixels = PicoFrontend::videoFramebufferRgb565();
    std::fill(pixels.begin(), pixels.end(), uint16_t(0));
    PicoFrontend::startVideo();
    if (!doom_wad_validate())
        board_fatal("No valid WAD pack at flash offset 1 MiB; build/upload the WAD UF2");
    std::printf("WAD: %s, %u bytes\n", doom_wad_name(), unsigned(doom_wad_size()));
    char name[] = "doom_pico", iwad[] = "-iwad", noSound[] = "-nosound", noMusic[] = "-nomusic";
    char* args[]{name, iwad, const_cast<char*>(doom_wad_name()), noSound, noMusic};
    doomgeneric_Create(5, args);
    // Initialization and asset setup are excluded from steady-state timing/FPS.
    frameStats = {};
    while (true) {
        tickTiming.begin(time_us_64());
        doomgeneric_Tick();
        tickTiming.finish(time_us_64());
        timingWindow.add(tickTiming);
        // Diagnostics are outside measured engine iterations. Their cost remains
        // visible in wall-clock FPS and the next completed-frame interval.
        reportStats(time_us_64());
    }
}

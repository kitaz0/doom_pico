#pragma once
#include <cstdint>
#include <span>
namespace PicoFrontend {
void startVideo();
std::span<uint8_t> videoFramebuffer();
// Available when this source is built with PICO_VIDEO_RGB565.
std::span<uint16_t> videoFramebufferRgb565();
} // namespace PicoFrontend

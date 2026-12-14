#ifndef __PSRAM_H__
#define __PSRAM_H__

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/structs/qmi.h"
#include "hardware/regs/qmi.h"
#include "hardware/structs/xip.h"
#include "pico/bootrom.h"

#define PSRAM_BASE 0x11000000
#define PSRAM_BASE_UNCACHED 0x15000000
#define PSRAM_SIZE_BYTES (8 * 1024 * 1024) // 8 MiB, typical size for APS6404
#define PSRAM_CS_PIN 0

#ifdef __cplusplus
extern "C" {
#endif
size_t __no_inline_not_in_flash_func(psram_detect)();
size_t __no_inline_not_in_flash_func(psram_init)(uint cs_pin);
void __not_in_flash_func(benchmark_psram_no_malloc)();

#ifdef __cplusplus
}
#endif
#endif // __PSRAM_H__
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Alignment covers the scalar and pointer types used by the engine on this target.
typedef union {
    long double value;
    void* pointer;
    long long integer;
} DoomHeapAlignment;
#define DOOM_ZONE_BYTES (6u * 1024u * 1024u)
#define DOOM_WAD_ADDRESS 0x10100000u
#define DOOM_FLASH_END 0x11000000u
typedef struct {
    size_t capacity, allocated, peak, free_bytes, largest_free;
} DoomHeapStats;
DoomHeapStats doom_heap_stats(void);
void doom_heap_init(void* base, size_t bytes);
void* doom_malloc(size_t size);
void* doom_calloc(size_t count, size_t size);
void* doom_realloc(void* ptr, size_t size);
void doom_free(void* ptr);
int doom_wad_validate(void);
const uint8_t* doom_wad_data(void);
size_t doom_wad_size(void);
const char* doom_wad_name(void);
int doom_wad_matches(const char* path);
void board_fatal(const char* message);
#ifdef __cplusplus
}
#endif

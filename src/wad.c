#include "board.h"
#include "w_file.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>
// Metadata and WAD data are programmed separately from the executable.
// Header: magic[8], length LE32, CRC32 LE32, filename[32], reserved[16].
static const uint8_t* header = (const uint8_t*)DOOM_WAD_ADDRESS;
static uint32_t length;
static uint32_t le32(const uint8_t* p) {
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
const uint8_t* doom_wad_data(void) {
    return header + 64;
}
size_t doom_wad_size(void) {
    return length;
}
const char* doom_wad_name(void) {
    return (const char*)(header + 16);
}
int doom_wad_validate(void) {
    if (memcmp(header, "DWADRP23", 8))
        return 0;
    length = le32(header + 8);
    if (length < 12 || length > DOOM_FLASH_END - DOOM_WAD_ADDRESS - 64 ||
        !memchr(header + 16, 0, 32))
        return 0;
    const uint8_t* wad = doom_wad_data();
    if (memcmp(wad, "IWAD", 4))
        return 0;
    const uint32_t count = le32(wad + 4), directory = le32(wad + 8);
    if (directory > length || count > (length - directory) / 16)
        return 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* entry = wad + directory + i * 16;
        const uint32_t offset = le32(entry), size = le32(entry + 4);
        if (offset > length || size > length - offset)
            return 0;
    }
    return 1;
}
int doom_wad_matches(const char* path) {
    if (!path || !length)
        return 0;
    const char* base = path;
    for (const char* p = path; *p; ++p)
        if (*p == '/' || *p == '\\')
            base = p + 1;
    const char* name = doom_wad_name();
    while (*base && *name && tolower((unsigned char)*base) == tolower((unsigned char)*name)) {
        ++base;
        ++name;
    }
    return !*base && !*name;
}
static wad_file_t mapped_wad;
extern wad_file_class_t stdc_wad_file;
static wad_file_t* open_wad(char* path) {
    if (!doom_wad_matches(path))
        return NULL;
    mapped_wad.file_class = &stdc_wad_file;
    mapped_wad.mapped = (uint8_t*)doom_wad_data();
    mapped_wad.length = length;
    return &mapped_wad;
}
static void close_wad(wad_file_t* wad) {
    (void)wad;
}
static size_t read_wad(wad_file_t* wad, unsigned offset, void* buffer, size_t bytes) {
    if (offset > wad->length)
        return 0;
    if (bytes > wad->length - offset)
        bytes = wad->length - offset;
    memcpy(buffer, wad->mapped + offset, bytes);
    return bytes;
}
wad_file_class_t stdc_wad_file = {open_wad, close_wad, read_wad};
int __wrap_M_FileExists(char* path) {
    return doom_wad_matches(path);
}
uint8_t* __wrap_I_ZoneBase(int* size) {
    *size = DOOM_ZONE_BYTES;
    return (uint8_t*)0x11000000u;
}

// No writable filesystem in this first firmware target.
#include <errno.h>
void __wrap_M_MakeDirectory(char* path) {
    (void)path;
}
int _unlink(const char* path) {
    (void)path;
    errno = EROFS;
    return -1;
}
int _link(const char* from, const char* to) {
    (void)from;
    (void)to;
    errno = EROFS;
    return -1;
}

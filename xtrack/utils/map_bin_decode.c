#include "map_bin_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * LVGL 9.5 ships its own LZ4 block decoder (src/libs/lz4/lz4.c) when
 * LV_USE_LZ4_INTERNAL is enabled.  Both the simulator (sim/lv_conf.h) and the
 * board (sdkconfig) turn it on, so the symbol is available for map tiles.
 */
extern int LZ4_decompress_safe(const char *src, char *dst, int compressedSize, int dstCapacity);

/* Layout of lv_image_header_t (12 bytes) + lv_image_compressed_t (12 bytes). */
#define MAP_BIN_HEADER_BYTES      24
#define MAP_BIN_MAX_COMPRESSED    (1024u * 1024u)
#define MAP_BIN_OFFSET_CF         1
#define MAP_BIN_OFFSET_FLAGS      2
#define MAP_BIN_OFFSET_WIDTH      4
#define MAP_BIN_OFFSET_HEIGHT     6
#define MAP_BIN_OFFSET_STRIDE     8
#define MAP_BIN_OFFSET_METHOD     12
#define MAP_BIN_OFFSET_COMPRESSED 16
#define MAP_BIN_OFFSET_RAW        20
#define MAP_BIN_MAGIC_LV9         0x19
#define MAP_BIN_CF_RGB565         0x12
#define MAP_BIN_FLAG_COMPRESSED   0x0008
#define MAP_BIN_METHOD_LZ4        0x02
#define MAP_BIN_PIXEL_BYTES       2

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool header_parse(const uint8_t *header, uint32_t *out_compressed_size)
{
    /* LVGL 9 image header: magic 0x19, RGB565 0x12, compressed flag 0x0008. */
    if (header[0] != MAP_BIN_MAGIC_LV9 || header[MAP_BIN_OFFSET_CF] != MAP_BIN_CF_RGB565 ||
        (read_u16(header + MAP_BIN_OFFSET_FLAGS) & MAP_BIN_FLAG_COMPRESSED) == 0 ||
        read_u16(header + MAP_BIN_OFFSET_WIDTH) != MAP_BIN_TILE_SIZE ||
        read_u16(header + MAP_BIN_OFFSET_HEIGHT) != MAP_BIN_TILE_SIZE ||
        read_u16(header + MAP_BIN_OFFSET_STRIDE) != MAP_BIN_TILE_SIZE * MAP_BIN_PIXEL_BYTES) {
        return false;
    }

    const uint32_t method        = read_u32(header + MAP_BIN_OFFSET_METHOD);
    const uint32_t compressed_sz = read_u32(header + MAP_BIN_OFFSET_COMPRESSED);
    const uint32_t raw_sz        = read_u32(header + MAP_BIN_OFFSET_RAW);
    if (method != MAP_BIN_METHOD_LZ4 || raw_sz != MAP_BIN_TILE_BYTES || compressed_sz == 0 ||
        compressed_sz > MAP_BIN_MAX_COMPRESSED) {
        return false;
    }
    *out_compressed_size = compressed_sz;
    return true;
}

bool map_bin_decode_file_rgb565(const char *path, void *out_pixels, size_t out_size)
{
    if (path == NULL || out_pixels == NULL || out_size < MAP_BIN_TILE_BYTES) {
        return false;
    }

    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return false;
    }

    uint8_t *compressed = NULL;
    bool ok             = false;
    uint8_t header[MAP_BIN_HEADER_BYTES];
    uint32_t compressed_sz = 0;

    if (fread(header, 1, sizeof(header), fp) == sizeof(header) &&
        header_parse(header, &compressed_sz) && (compressed = malloc(compressed_sz)) != NULL &&
        fread(compressed, 1, compressed_sz, fp) == compressed_sz) {
        const int ret = LZ4_decompress_safe((const char *)compressed, (char *)out_pixels,
                                            (int)compressed_sz, MAP_BIN_TILE_BYTES);
        ok            = ret == MAP_BIN_TILE_BYTES;
    }

    free(compressed);
    fclose(fp);
    return ok;
}

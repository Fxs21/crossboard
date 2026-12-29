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

#define MAP_BIN_HEADER_BYTES   24
#define MAP_BIN_MAX_COMPRESSED (1024u * 1024u)

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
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

    if (fread(header, 1, sizeof(header), fp) != sizeof(header)) {
        goto done;
    }

    const uint8_t magic          = header[0];
    const uint8_t color_format   = header[1];
    const uint16_t flags         = read_u16(header + 2);
    const uint16_t width         = read_u16(header + 4);
    const uint16_t height        = read_u16(header + 6);
    const uint16_t stride        = read_u16(header + 8);
    const uint32_t method        = read_u32(header + 12);
    const uint32_t compressed_sz = read_u32(header + 16);
    const uint32_t raw_sz        = read_u32(header + 20);

    /* LVGL 9 image header: magic 0x19, RGB565 0x12, compressed flag 0x0008. */
    if (magic != 0x19 || color_format != 0x12 || (flags & 0x0008) == 0 ||
        width != MAP_BIN_TILE_SIZE || height != MAP_BIN_TILE_SIZE ||
        stride != MAP_BIN_TILE_SIZE * 2) {
        goto done;
    }
    /* Compression header: method 0x02 = LZ4, raw size = 256*256*2. */
    if (method != 0x02 || raw_sz != MAP_BIN_TILE_BYTES || compressed_sz == 0 ||
        compressed_sz > MAP_BIN_MAX_COMPRESSED) {
        goto done;
    }

    compressed = malloc(compressed_sz);
    if (compressed == NULL) {
        goto done;
    }
    if (fread(compressed, 1, compressed_sz, fp) != compressed_sz) {
        goto done;
    }

    const int ret = LZ4_decompress_safe((const char *)compressed, (char *)out_pixels,
                                        (int)compressed_sz, MAP_BIN_TILE_BYTES);
    ok            = ret == MAP_BIN_TILE_BYTES;

done:
    free(compressed);
    fclose(fp);
    return ok;
}

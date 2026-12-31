/**
 * @file  welcome_anim.c
 * @brief Decode the compressed Welcome boot animation into RGB565 frames
 */
#include "welcome_anim.h"

#include <stdlib.h>
#include <string.h>

#include "log.h"

#define TAG "welcome_anim"

#define WELCOME_MAGIC               "WLCM"
#define WELCOME_VERSION             1u
#define WELCOME_HEADER_FIXED        16u
#define WELCOME_PALETTE_BYTES(n)    ((size_t)(n) * sizeof(uint16_t))
#define WELCOME_DURATION_BYTES(n)   ((size_t)(n) * sizeof(uint16_t))
#define WELCOME_SIZE_BYTES(n)       ((size_t)(n) * sizeof(uint32_t))
#define WELCOME_VARINT_MAX_BYTES    4u
#define WELCOME_MAX_SPANS_PER_FRAME 2048u

extern int LZ4_decompress_safe(const char *src, char *dst, int compressedSize, int dstCapacity);

struct welcome_anim_t {
    uint8_t *raw;
    uint8_t *indices;
    uint16_t *palette;
    size_t durations_offset;
    size_t sizes_offset;
    size_t payload_offset;
    size_t payload_size;
    size_t delta_cursor;
    uint32_t width;
    uint32_t height;
    uint32_t palette_count;
    uint32_t frame_count;
    uint32_t frame_index;
    bool failed;
};

static uint16_t read_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool layout_parse(welcome_anim_t *anim)
{
    const welcome_anim_info_t *info = &welcome_anim_info;
    if (info->compressed_size == 0 || info->raw_size < WELCOME_HEADER_FIXED ||
        info->frame_count == 0 || info->palette_count == 0 || info->palette_count > 256u) {
        return false;
    }

    anim->raw = (uint8_t *)malloc(info->raw_size);
    if (anim->raw == NULL) {
        LOG_E(TAG, "cannot allocate %u-byte animation buffer", (unsigned)info->raw_size);
        return false;
    }

    const int decoded = LZ4_decompress_safe((const char *)welcome_anim_lz4, (char *)anim->raw,
                                            (int)info->compressed_size, (int)info->raw_size);
    if (decoded != (int)info->raw_size) {
        LOG_E(TAG, "LZ4 decode failed: got %d, expected %u", decoded, (unsigned)info->raw_size);
        return false;
    }
    if (memcmp(anim->raw, WELCOME_MAGIC, 4) != 0 || read_u16(anim->raw + 4) != WELCOME_VERSION) {
        LOG_E(TAG, "invalid animation header");
        return false;
    }

    const uint16_t width         = read_u16(anim->raw + 6);
    const uint16_t height        = read_u16(anim->raw + 8);
    const uint16_t palette_count = read_u16(anim->raw + 10);
    const uint16_t frame_count   = read_u16(anim->raw + 12);
    if (width != info->width || height != info->height || palette_count != info->palette_count ||
        frame_count != info->frame_count) {
        LOG_E(TAG, "animation metadata mismatch");
        return false;
    }

    anim->durations_offset = WELCOME_HEADER_FIXED + WELCOME_PALETTE_BYTES(palette_count);
    anim->sizes_offset     = anim->durations_offset + WELCOME_DURATION_BYTES(frame_count);
    anim->payload_offset   = anim->sizes_offset + WELCOME_SIZE_BYTES(frame_count);
    if (anim->payload_offset > info->raw_size) {
        LOG_E(TAG, "animation header exceeds raw buffer");
        return false;
    }
    anim->width         = width;
    anim->height        = height;
    anim->palette_count = palette_count;
    anim->frame_count   = frame_count;
    anim->payload_size  = info->raw_size - anim->payload_offset;

    anim->palette = (uint16_t *)malloc(WELCOME_PALETTE_BYTES(palette_count));
    if (anim->palette == NULL) {
        LOG_E(TAG, "cannot allocate animation palette");
        return false;
    }
    for (uint32_t i = 0; i < palette_count; i++) {
        anim->palette[i] = read_u16(anim->raw + WELCOME_HEADER_FIXED + i * sizeof(uint16_t));
    }

    size_t total = 0;
    for (uint32_t i = 0; i < frame_count; i++) {
        const uint32_t size = read_u32(anim->raw + anim->sizes_offset + i * sizeof(uint32_t));
        if (size == 0 || size > anim->payload_size - total) {
            LOG_E(TAG, "invalid animation frame size at %u", (unsigned)i);
            return false;
        }
        total += size;
    }
    if (total != anim->payload_size) {
        LOG_E(TAG, "animation payload size mismatch: %u != %u", (unsigned)total,
              (unsigned)anim->payload_size);
        return false;
    }

    anim->indices = (uint8_t *)calloc((size_t)width * height, sizeof(uint8_t));
    if (anim->indices == NULL) {
        LOG_E(TAG, "cannot allocate animation canvas");
        return false;
    }
    return true;
}

static bool read_varint(const uint8_t **cursor, const uint8_t *end, uint32_t *out)
{
    uint32_t value = 0;
    uint32_t shift = 0;
    for (uint32_t i = 0; i < WELCOME_VARINT_MAX_BYTES; i++) {
        if (*cursor >= end) {
            return false;
        }
        const uint8_t byte = *(*cursor)++;
        value |= (uint32_t)(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0) {
            *out = value;
            return true;
        }
        shift += 7;
    }
    return false;
}

static bool delta_apply(welcome_anim_t *anim, const uint8_t *delta, uint32_t delta_size)
{
    const uint8_t *cursor = delta;
    const uint8_t *end    = delta + delta_size;
    uint32_t span_count   = 0;
    if (!read_varint(&cursor, end, &span_count) || span_count > WELCOME_MAX_SPANS_PER_FRAME) {
        return false;
    }

    int32_t last_y = -1;
    for (uint32_t i = 0; i < span_count; i++) {
        uint32_t dy = 0, x = 0, len = 0;
        if (!read_varint(&cursor, end, &dy) || !read_varint(&cursor, end, &x) ||
            !read_varint(&cursor, end, &len)) {
            return false;
        }
        const int32_t y = last_y + (int32_t)dy;
        if (y < 0 || (uint32_t)y >= anim->height || x >= anim->width || len == 0 ||
            len > anim->width - x || (size_t)(end - cursor) < len) {
            return false;
        }
        memcpy(anim->indices + (size_t)(uint32_t)y * anim->width + x, cursor, len);
        cursor += len;
        last_y = y;
    }
    return cursor == end;
}

static bool output_rgb565(const welcome_anim_t *anim, uint16_t *out_pixels)
{
    const size_t pixels = (size_t)anim->width * anim->height;
    for (size_t i = 0; i < pixels; i++) {
        const uint8_t index = anim->indices[i];
        if (index >= anim->palette_count) {
            return false;
        }
        out_pixels[i] = anim->palette[index];
    }
    return true;
}

welcome_anim_t *welcome_anim_create(void)
{
    welcome_anim_t *anim = (welcome_anim_t *)calloc(1, sizeof(*anim));
    if (anim == NULL) {
        return NULL;
    }
    if (!layout_parse(anim)) {
        welcome_anim_delete(anim);
        return NULL;
    }
    return anim;
}

void welcome_anim_delete(welcome_anim_t *anim)
{
    if (anim == NULL) {
        return;
    }
    free(anim->indices);
    free(anim->palette);
    free(anim->raw);
    free(anim);
}

bool welcome_anim_next_frame(welcome_anim_t *anim, void *out_pixels, size_t out_pixels_size,
                             uint32_t *out_delay_ms)
{
    if (anim == NULL || out_pixels == NULL || out_delay_ms == NULL || anim->failed ||
        anim->frame_index >= anim->frame_count) {
        return false;
    }
    const size_t pixels = (size_t)anim->width * anim->height;
    if (out_pixels_size < pixels * sizeof(uint16_t)) {
        anim->failed = true;
        return false;
    }

    const uint32_t delta_size =
        read_u32(anim->raw + anim->sizes_offset + anim->frame_index * sizeof(uint32_t));
    if (anim->delta_cursor > anim->payload_size ||
        delta_size > anim->payload_size - anim->delta_cursor) {
        anim->failed = true;
        return false;
    }
    const uint8_t *delta = anim->raw + anim->payload_offset + anim->delta_cursor;
    anim->delta_cursor += delta_size;

    if (!delta_apply(anim, delta, delta_size) || !output_rgb565(anim, (uint16_t *)out_pixels)) {
        LOG_E(TAG, "cannot decode animation frame %u", (unsigned)anim->frame_index);
        anim->failed = true;
        return false;
    }
    *out_delay_ms =
        read_u16(anim->raw + anim->durations_offset + anim->frame_index * sizeof(uint16_t));
    anim->frame_index++;
    return true;
}
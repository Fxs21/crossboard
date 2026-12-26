/**
 * @file  nmea_parser.h
 * @brief Streaming NMEA 0183 parser for RMC and GGA sentences
 *
 * The parser consumes raw bytes and updates one hal_gps_info_t snapshot.
 * It accepts any two-character talker prefix followed by RMC or GGA and
 * validates the sentence checksum. RMC updates position, speed, course and
 * validity; GGA updates position, altitude, satellites and validity.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "hal/hal_gps.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct nmea_parser_t nmea_parser_t;

struct nmea_parser_t {
    hal_gps_info_t fix;            /**< Latest fix or validity state */
    uint32_t sentence_count;       /**< Complete sentences seen after '$' */
    uint32_t checksum_error_count; /**< Sentences with a bad checksum */
    uint32_t malformed_count;      /**< Missing checksum, long lines or bad fields */
    uint32_t ignored_count;        /**< Checksum-correct sentences of other types */
    uint32_t update_count;         /**< RMC/GGA sentences applied to fix */

    struct {
        char line[128];
        size_t line_length;
        uint8_t in_sentence;
        uint8_t discarding;
    } priv;
};

/**
 * @brief  Reset the parser and its fix to zero.
 * @param  parser: Parser instance
 * @retval None
 */
void nmea_parser_init(nmea_parser_t *parser);

/**
 * @brief  Feed raw bytes into the parser.
 * @param  parser: Parser instance
 * @param  data: Byte buffer, may contain partial sentences
 * @param  length: Number of bytes in data
 * @retval Number of RMC/GGA sentences that updated the fix
 * @note   Bytes before the next '$' are ignored. A complete line without a
 *         valid checksum or structure is counted and discarded.
 */
size_t nmea_parser_feed(nmea_parser_t *parser, const uint8_t *data, size_t length);

/**
 * @brief  Get the current fix snapshot.
 * @param  parser: Parser instance
 * @retval Pointer to the fix, or NULL when parser is NULL
 */
const hal_gps_info_t *nmea_parser_get_fix(const nmea_parser_t *parser);

#ifdef __cplusplus
}
#endif

/**
 * @file  track_simplifier.h
 * @brief Online polyline simplification for track display
 *
 * Keeps the first point, the last point, and any point where the incoming
 * point deviates from the current segment by more than the tolerance or
 * reverses direction. No points are allocated here; the caller provides the
 * output buffer.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct track_point_t track_point_t;

struct track_point_t {
    double x;
    double y;
};

typedef struct track_simplifier_t track_simplifier_t;

struct track_simplifier_t {
    track_point_t *points; /**< Caller-owned output buffer */
    size_t capacity;       /**< Maximum number of output points */
    size_t count;          /**< Number of points currently in points */
    double tolerance;      /**< Maximum deviation from the reference line */

    bool has_last;               /**< At least one input point has been seen */
    bool has_ref;                /**< Reference line end point is set */
    bool overflowed;             /**< Output buffer ran out of space */
    track_point_t segment_start; /**< Reference line start (last emitted point) */
    track_point_t ref_line_end;  /**< Reference line end (last accepted point) */
    track_point_t last;          /**< Most recent input point, for reversal check */
};

/**
 * @brief  Initialize the simplifier with a caller-owned output buffer.
 * @param  simplifier: Simplifier instance
 * @param  points: Output buffer, may be NULL when capacity is 0
 * @param  capacity: Number of track_point_t elements in points
 * @param  tolerance: Maximum deviation before accepting the previous point;
 *                    values <= 0 emit every unique point
 * @retval None
 */
void track_simplifier_init(track_simplifier_t *simplifier, track_point_t *points, size_t capacity,
                           double tolerance);

/**
 * @brief  Add an input point to the track.
 * @param  simplifier: Simplifier instance
 * @param  x: Point X coordinate in the same units as tolerance
 * @param  y: Point Y coordinate in the same units as tolerance
 * @retval None
 * @note   Consecutive duplicate points are ignored. Emitted points are
 *         appended to the caller-provided buffer; if the buffer is full,
 *         overflowed is set and count stops growing.
 */
void track_simplifier_push(track_simplifier_t *simplifier, double x, double y);

/**
 * @brief  Emit the final input point and close the current segment.
 * @param  simplifier: Simplifier instance
 * @retval None
 * @note   Repeated calls without new input are no-ops.
 */
void track_simplifier_flush(track_simplifier_t *simplifier);

#ifdef __cplusplus
}
#endif

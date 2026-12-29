#include "track_simplifier.h"

#include <math.h>
#include <string.h>

static bool point_equals(const track_point_t *left, const track_point_t *right)
{
    return left->x == right->x && left->y == right->y;
}

static void emit_point(track_simplifier_t *simplifier, const track_point_t *point)
{
    if (simplifier->count > 0 && point_equals(&simplifier->points[simplifier->count - 1], point)) {
        return;
    }
    if (simplifier->count >= simplifier->capacity) {
        simplifier->overflowed = true;
        return;
    }
    simplifier->points[simplifier->count++] = *point;
}

static double distance_to_line(const track_point_t *start, const track_point_t *end,
                               const track_point_t *point)
{
    const double delta_x = end->x - start->x;
    const double delta_y = end->y - start->y;
    const double length  = sqrt(delta_x * delta_x + delta_y * delta_y);
    if (length <= 0.0) {
        return 0.0;
    }
    const double cross = (point->x - start->x) * delta_y - (point->y - start->y) * delta_x;
    return fabs(cross) / length;
}

static bool direction_reversed(const track_point_t *start, const track_point_t *end,
                               const track_point_t *point)
{
    const double segment_x = end->x - start->x;
    const double segment_y = end->y - start->y;
    const double next_x    = point->x - end->x;
    const double next_y    = point->y - end->y;
    return next_x * segment_x + next_y * segment_y < 0.0;
}

void track_simplifier_init(track_simplifier_t *simplifier, track_point_t *points, size_t capacity,
                           double tolerance)
{
    if (simplifier == NULL) {
        return;
    }
    memset(simplifier, 0, sizeof(*simplifier));
    simplifier->points    = points;
    simplifier->capacity  = capacity;
    simplifier->tolerance = tolerance > 0.0 ? tolerance : 0.0;
}

void track_simplifier_push(track_simplifier_t *simplifier, double x, double y)
{
    if (simplifier == NULL) {
        return;
    }

    const track_point_t point = {.x = x, .y = y};
    if (!simplifier->has_last) {
        simplifier->segment_start = point;
        simplifier->last          = point;
        simplifier->has_last      = true;
        simplifier->has_ref       = false;
        emit_point(simplifier, &point);
        return;
    }
    if (point_equals(&simplifier->last, &point)) {
        return;
    }
    if (simplifier->tolerance <= 0.0) {
        simplifier->last          = point;
        simplifier->segment_start = point;
        simplifier->has_ref       = false;
        emit_point(simplifier, &point);
        return;
    }
    if (!simplifier->has_ref) {
        simplifier->ref_line_end = point;
        simplifier->last         = point;
        simplifier->has_ref      = true;
        return;
    }

    /*
     * The reference line is anchored between the last emitted point and the
     * point that established the line, not the latest input point.  Using the
     * latest input point here keeps rotating the line with every step and
     * lets a curved track collapse to a handful of points.
     */
    const double deviation =
        distance_to_line(&simplifier->segment_start, &simplifier->ref_line_end, &point);
    if (deviation > simplifier->tolerance ||
        direction_reversed(&simplifier->segment_start, &simplifier->ref_line_end, &point)) {
        emit_point(simplifier, &simplifier->last);
        simplifier->segment_start = simplifier->last;
        simplifier->ref_line_end  = point;
    }
    simplifier->last = point;
}

void track_simplifier_flush(track_simplifier_t *simplifier)
{
    if (simplifier == NULL || !simplifier->has_last) {
        return;
    }
    emit_point(simplifier, &simplifier->last);
    simplifier->segment_start = simplifier->last;
    simplifier->has_ref       = false;
}

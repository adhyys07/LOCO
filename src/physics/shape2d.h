#pragma once

#include "core/math2d.h"

#include <algorithm>

struct AABB2 {
    Vector2 min;
    Vector2 max;

    bool overlaps(const AABB2& other) const {
        return min.x < other.max.x &&
               max.x > other.min.x &&
               min.y < other.max.y &&
               max.y > other.min.y;
    }
};

enum class ShapeType {
    Box,
    Circle
};

struct Shape2D {
    ShapeType type = ShapeType::Box;

    Vector2 half_extents{16.0f, 16.0f};
    float radius = 16.0f;

    AABB2 aabb(const Vector2& center) const {
        const Vector2 extents =
            type == ShapeType::Box
                ? half_extents
                : Vector2(radius, radius);

        return {
            center - extents,
            center + extents
        };
    }

    float min_extent() const {
        return type == ShapeType::Box
            ? std::min(half_extents.x, half_extents.y)
            : radius;
    }
};
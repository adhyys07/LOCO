#pragma once

#include "physics/shape2d.h"

struct Manifold {
    Vector2 normal;
    float depth = 0.0f;
};

bool collide(
    const Shape2D& a,
    const Vector2& pa,
    const Shape2D& b,
    const Vector2& pb,
    Manifold& out
);

struct RayHit {
    float t = 1.0f;
    Vector2 normal;
};

bool raycast_shape(
    const Vector2& from,
    const Vector2& delta,
    const Shape2D& shape,
    const Vector2& center,
    RayHit& out
);
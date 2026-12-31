#include "physics/collision.h"
#include <algorithm>
#include <cmath>
#include <utility>

static float sign_nz(float v) { return v < 0.0f ? -1.0f : 1.0f; }

static bool box_box(const Vector2& ha, const Vector2& pa,
                    const Vector2& hb, const Vector2& pb, Manifold& m) {
    Vector2 d = pb - pa;
    float ox = ha.x + hb.x - std::fabs(d.x);
    if (ox <= 0.0f) return false;
    float oy = ha.y + hb.y - std::fabs(d.y);
    if (oy <= 0.0f) return false;
    if (ox < oy) { m.normal = {sign_nz(d.x), 0.0f}; m.depth = ox; }
    else         { m.normal = {0.0f, sign_nz(d.y)}; m.depth = oy; }
    return true;
}

static bool circle_circle(float ra, const Vector2& pa,
                          float rb, const Vector2& pb, Manifold& m) {
    Vector2 d = pb - pa;
    float r = ra + rb;
    float d2 = d.length_squared();
    if (d2 >= r * r) return false;
    float dist = std::sqrt(d2);
    m.normal = dist > 1e-6f ? d / dist : Vector2(0.0f, 1.0f);
    m.depth  = r - dist;
    return true;
}

static bool box_circle(const Vector2& he, const Vector2& pbox,
                       float r, const Vector2& pc, Manifold& m) {
    Vector2 d = pc - pbox;
    Vector2 closest(std::clamp(d.x, -he.x, he.x), std::clamp(d.y, -he.y, he.y));
    bool inside = closest.x == d.x && closest.y == d.y;
    if (!inside) {
        Vector2 diff = d - closest;
        float d2 = diff.length_squared();
        if (d2 >= r * r) return false;
        float dist = std::sqrt(d2);
        m.normal = diff / dist;
        m.depth  = r - dist;
        return true;
    }

    float px = he.x - std::fabs(d.x), py = he.y - std::fabs(d.y);
    if (px < py) { m.normal = {sign_nz(d.x), 0.0f}; m.depth = px + r; }
    else         { m.normal = {0.0f, sign_nz(d.y)}; m.depth = py + r; }
    return true;
}

bool collide(const Shape2D& a, const Vector2& pa,
             const Shape2D& b, const Vector2& pb, Manifold& out) {
    using T = ShapeType;
    if (a.type == T::Box && b.type == T::Box)
        return box_box(a.half_extents, pa, b.half_extents, pb, out);
    if (a.type == T::Circle && b.type == T::Circle)
        return circle_circle(a.radius, pa, b.radius, pb, out);
    if (a.type == T::Box)
        return box_circle(a.half_extents, pa, b.radius, pb, out);
    if (!box_circle(b.half_extents, pb, a.radius, pa, out)) return false;
    out.normal = -out.normal;
    return true;
}

static bool ray_box(const Vector2& o, const Vector2& d, const Vector2& c,
                     const Vector2& he, RayHit& hit) {
    float tmin = 0.0f, tmax = 1.0f;
    Vector2 n;
    const float oc[2] = {o.x, o.y}, dc[2] = {d.x, d.y};
    const float lo[2] = {c.x - he.x, c.y - he.y};
    const float hi[2] = {c.x + he.x, c.y + he.y};
    for (int i = 0; i < 2; ++i) {
        if (std::fabs(dc[i]) < 1e-8f) { 
           if (oc[i] <= lo[i] || oc[i] >= hi[i]) return false;
            continue;
        }
        float inv = 1.0f / dc[i];
        float t1 = (lo[i] - oc[i]) * inv, t2 = (hi[i] - oc[i]) * inv;
        float face = -1.0f;                     
        if (t1 > t2) { std::swap(t1, t2); face = 1.0f; }
        if (t1 > tmin) { tmin = t1; n = i == 0 ? Vector2(face, 0) : Vector2(0, face); }
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }
    if (n.x == 0.0f && n.y == 0.0f) return false;  
    hit.t = tmin;
    hit.normal = n;
    return true;
}

static bool ray_circle(const Vector2& o, const Vector2& d, const Vector2& c,
                       float r, RayHit& hit) {
    Vector2 m = o - c;
    float cc = m.length_squared() - r * r;
    if (cc <= 0.0f) return false;               
    float a = d.length_squared();
    if (a < 1e-12f) return false;
    float b = m.dot(d);
    float disc = b * b - a * cc;
    if (disc < 0.0f) return false;
    float t = (-b - std::sqrt(disc)) / a;
    if (t < 0.0f || t > 1.0f) return false;
    hit.t = t;
    hit.normal = (o + d * t - c).normalized();
    return true;
}

bool raycast_shape(const Vector2& from, const Vector2& delta,
                   const Shape2D& s, const Vector2& center, RayHit& out) {
    return s.type == ShapeType::Box
        ? ray_box(from, delta, center, s.half_extents, out)
        : ray_circle(from, delta, center, s.radius, out);
}
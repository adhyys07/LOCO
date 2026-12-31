#include "physics/physics_debug.h"
#include "physics/physics_body_2d.h"
#include <algorithm>
#include <cmath>
#include <vector>

static Color color_for(BodyKind k) {
    switch (k) {
        case BodyKind::Static:    return {0.3f, 0.6f, 1.0f, 0.35f};
        case BodyKind::Rigid:     return {1.0f, 0.6f, 0.2f, 0.35f};
        case BodyKind::Character: return {0.3f, 1.0f, 0.4f, 0.35f};
        case BodyKind::Area:      return {0.8f, 0.4f, 1.0f, 0.25f};
    }
    return {};
}

void PhysicsDebugDraw::draw(Node* root, RenderingServer& rs) {
    if (!root) return;
    if (!m_circle) {
        const int N = 64;
        std::vector<unsigned char> px(N * N * 4, 255);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                float dx = x + 0.5f - N * 0.5f, dy = y + 0.5f - N * 0.5f;
                float a = std::clamp(N * 0.5f - std::sqrt(dx * dx + dy * dy), 0.0f, 1.0f);
                px[(y * N + x) * 4 + 3] = (unsigned char)(a * 255.0f);
            }
        m_circle = rs.create_texture(px.data(), N, N);
    }
    draw_node(root, rs);
}

void PhysicsDebugDraw::draw_node(Node* n, RenderingServer& rs) {
    if (auto* co = dynamic_cast<CollisionObject2D*>(n); co && !co->disabled) {
        const Shape2D& s = co->shape;
        Vector2 ext = s.type == ShapeType::Box ? s.half_extents : Vector2(s.radius, s.radius);
        DrawItem item;
        item.transform = Transform2D::from_trs(co->shape_center() - ext, 0.0f, {1, 1});
        item.size      = ext * 2.0f;
        item.modulate  = color_for(co->body_kind());
        item.texture   = s.type == ShapeType::Box ? rs.white_texture() : m_circle;
        item.z_index   = 4096;  
        rs.submit(item);
    }
    for (auto& c : n->get_children()) draw_node(c.get(), rs);
}
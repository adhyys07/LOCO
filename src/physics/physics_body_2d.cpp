#include "physics/physics_body_2d.h"
#include "physics/physics_world.h"
#include <algorithm>
#include <cmath>

void CharacterBody2D::move_and_slide(float dt) {
    m_onFloor = m_onWall = m_onCeiling = false;
    m_floorNormal = {};

    PhysicsWorld* world = get_physics_world();
    if (!world || disabled) {
        set_global_position(get_global_position() + velocity * dt);
        return;
    }

    Vector2 motion = velocity * dt;
    int steps = (int)std::ceil(motion.length() / std::max(shape.min_extent(), 1.0f));
    steps = std::clamp(steps, 1, 16);
    Vector2 step = motion * (1.0f / (float)steps);
    const float floorCos = std::cos(floor_max_angle);
    const Vector2 upDirection = up_direction.length_squared() > 0.000001f
        ? up_direction.normalized() : Vector2(0.0f, -1.0f);

    for (int s = 0; s < steps; ++s) {
        set_global_position(get_global_position() + step);

        for (int i = 0; i < max_slides; ++i) {
            Contact c;
            if (!world->deepest_penetration(*this, c)) break;
            set_global_position(get_global_position() + c.normal * c.depth);

            float up = c.normal.dot(upDirection);
            bool floor = up >= floorCos, ceiling = up <= -floorCos;
            if (floor)        { m_onFloor = true; m_floorNormal = c.normal; }
            else if (ceiling) m_onCeiling = true;
            else              m_onWall = true;

            float vn = velocity.dot(c.normal);
            if (vn < 0.0f) {
                if (push_rigid_bodies && !floor && !ceiling &&
                    c.collider->body_kind() == BodyKind::Rigid) {
                    auto* rb = static_cast<RigidBody2D*>(c.collider);
                    Vector2 dir = -c.normal;
                    float along = rb->linear_velocity.dot(dir);
                    if (rb->inv_mass() > 0.0f && -vn > along)
                        rb->linear_velocity += dir * (-vn - along);
                }
                velocity -= c.normal * vn;     // keep only the sliding part
            }
            float sn = step.dot(c.normal);
            if (sn < 0.0f) step -= c.normal * sn;
        }
    }
    world->refresh(*this);
}

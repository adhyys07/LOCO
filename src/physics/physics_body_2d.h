#pragma once
#include "scene/node2d.h"
#include "physics/shape2d.h"
#include <cstdint>
#include <functional>
#include <vector>

class PhysicsWorld;

enum class BodyKind { Static, Rigid, Character, Area };

class CollisionObject2D: public Node2D {
public:
    virtual BodyKind body_kind() const = 0;

    Shape2D  shape;
    Vector2  shape_offset{0, 0};
    uint32_t collision_layer = 1;  
    uint32_t collision_mask  = 1;
    float    friction = 0.5f;       
    float    bounce   = 0.0f;       
    bool     disabled = false;

    Vector2 shape_center() const { return get_global_position() + shape_offset; }
    AABB2   get_aabb() const     { return shape.aabb(shape_center()); }
    bool interacts_with(const CollisionObject2D& o) const {
        return (collision_mask & o.collision_layer) || (o.collision_mask & collision_layer);
    }

    uint64_t      get_physics_id() const    { return m_physicsId; }
    PhysicsWorld* get_physics_world() const { return m_world; } 

private:
    friend class PhysicsWorld;
    static uint64_t next_id() { static uint64_t n = 0; return ++n; }
    uint64_t      m_physicsId = next_id();
    PhysicsWorld* m_world = nullptr;
    int           m_index = -1;
};

class StaticBody2D : public CollisionObject2D {
public:
    const char* get_class() const override {
        return "StaticBody2D";
    }

    BodyKind body_kind() const override {
        return BodyKind::Static;
    }
};
class RigidBody2D : public CollisionObject2D {
public:
    const char* get_class() const override { return "RigidBody2D"; }
    BodyKind body_kind() const override { return BodyKind::Rigid; }

    float    mass = 1.0f;
    float    gravity_scale = 1.0f;
    float    linear_damp = 1.0f;
    Vector2  linear_velocity;

    float inv_mass() const { return mass > 0.0f ? 1.0f / mass : 0.0f; }
    void  apply_impulse(const Vector2& j) { linear_velocity += j * inv_mass(); }
    void  apply_force(const Vector2& f)   { m_force += f; }  
private:
    friend class PhysicsWorld;
    Vector2 m_force;
};

class CharacterBody2D : public CollisionObject2D {
public:
    const char* get_class() const override { return "CharacterBody2D"; }
    BodyKind body_kind() const override { return BodyKind::Character; }

    Vector2 velocity;
    Vector2 up_direction{0, -1};
    float   floor_max_angle = 0.785398f;  
    int     max_slides = 4;
    bool    push_rigid_bodies = true;

    void move_and_slide(float dt);

    bool    is_on_floor() const      { return m_onFloor; }
    bool    is_on_wall() const       { return m_onWall; }
    bool    is_on_ceiling() const    { return m_onCeiling; }
    Vector2 get_floor_normal() const { return m_floorNormal; }

private:
    bool    m_onFloor = false, m_onWall = false, m_onCeiling = false;
    Vector2 m_floorNormal;
};

class Area2D : public CollisionObject2D {
public:
    const char* get_class() const override { return "Area2D"; }
    BodyKind body_kind() const override { return BodyKind::Area; }

    std::function<void(CollisionObject2D*)> on_body_entered;
    std::function<void(CollisionObject2D*)> on_body_exited;

    const std::vector<CollisionObject2D*>& get_overlapping_bodies() const { return m_overlapping; }

private:
    friend class PhysicsWorld;
    std::vector<uint64_t>           m_overlapIds;
    std::vector<CollisionObject2D*> m_overlapping;
};

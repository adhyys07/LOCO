#include "physics/physics_world.h"
#include "physics/physics_body_2d.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kBounceThreshold = 40.0f;  
constexpr float kSlop            = 0.5f;  
constexpr float kCorrection      = 0.6f;  

bool is_solid(const CollisionObject2D& o) { return o.body_kind() != BodyKind::Area; }

bool point_in_shape(const Shape2D& s, const Vector2& c, const Vector2& p) {
    Vector2 d = p - c;
    if (s.type == ShapeType::Box)
        return std::fabs(d.x) <= s.half_extents.x && std::fabs(d.y) <= s.half_extents.y;
    return d.length_squared() <= s.radius * s.radius;
}
} 

void PhysicsWorld::sync(Node* root) {
    m_bodies.clear();
    m_rigid.clear();
    m_areas.clear();
    m_live.clear();
    if (root) collect(root);

    for (Area2D* area : m_areas) {
        auto& ids = area->m_overlapIds;
        ids.erase(std::remove_if(ids.begin(), ids.end(),
                      [&](uint64_t id) { return m_live.count(id) == 0; }),
                  ids.end());
        area->m_overlapping.clear();
        for (uint64_t id : ids) area->m_overlapping.push_back(m_live[id]);
    }
    rebuild_broadphase();
}

void PhysicsWorld::collect(Node* n) {
    if (auto* co = dynamic_cast<CollisionObject2D*>(n)) {
        co->m_world = this;
        co->m_index = -1;
        m_live[co->m_physicsId] = co;
        if (!co->disabled) {
            co->m_index = (int)m_bodies.size();
            m_bodies.push_back(co);
            if (co->body_kind() == BodyKind::Rigid)
                m_rigid.push_back(static_cast<RigidBody2D*>(co));
            else if (co->body_kind() == BodyKind::Area)
                m_areas.push_back(static_cast<Area2D*>(co));
        } else if (co->body_kind() == BodyKind::Area) {
            auto* area = static_cast<Area2D*>(co);
            area->m_overlapIds.clear();
            area->m_overlapping.clear();
        }
    }
    for (auto& c : n->get_children()) collect(c.get());
}

void PhysicsWorld::rebuild_broadphase() {
    m_hash.clear();
    for (int i = 0; i < (int)m_bodies.size(); ++i)
        m_hash.insert(i, m_bodies[i]->get_aabb());
}

void PhysicsWorld::refresh(const CollisionObject2D& body) {
    if (body.m_world == this && body.m_index >= 0)
        m_hash.insert(body.m_index, body.get_aabb());
}

void PhysicsWorld::step(float dt) {
    for (RigidBody2D* rb : m_rigid) {
        float im = rb->inv_mass();
        if (im > 0.0f) {
            rb->linear_velocity += (gravity * rb->gravity_scale + rb->m_force * im) * dt;
            rb->linear_velocity *= 1.0f / (1.0f + rb->linear_damp * dt);
        }
        rb->m_force = {};
    }

    rebuild_broadphase();
    find_contacts();

    warm_start();
    for (int i = 0; i < solver_iterations; ++i)
        for (SolverContact& c : m_contacts) solve_contact(c);
    store_impulses();

    for (RigidBody2D* rb : m_rigid)
        if (rb->inv_mass() > 0.0f)
            rb->set_global_position(rb->get_global_position() + rb->linear_velocity * dt);

    correct_positions();

    rebuild_broadphase();
    update_areas();
}

void PhysicsWorld::find_contacts() {
    m_contacts.clear();
    for (RigidBody2D* a : m_rigid) {
        if (a->inv_mass() == 0.0f) continue;   
        const Vector2 pa = a->shape_center();
        m_hash.query(a->get_aabb(), m_candidates);

        for (int idx : m_candidates) {
            CollisionObject2D* b = m_bodies[idx];
            if (b == a || !is_solid(*b) || !a->interacts_with(*b)) continue;

            RigidBody2D* rb = nullptr;
            if (b->body_kind() == BodyKind::Rigid) {
                auto* r = static_cast<RigidBody2D*>(b);
                if (r->inv_mass() > 0.0f) {
                    if (idx < a->m_index) continue;  
                    rb = r;
                }
            }

            Manifold m;
            if (!collide(a->shape, pa, b->shape, b->shape_center(), m)) continue;

            SolverContact c;
            c.a = a;
            c.b = b;
            c.rb = rb;
            c.normal = m.normal;
            c.depth = m.depth;
            c.friction = std::sqrt(a->friction * b->friction);
            c.bounce = std::max(a->bounce, b->bounce);
            c.invMassSum = a->inv_mass() + (rb ? rb->inv_mass() : 0.0f);

            Vector2 vb = rb ? rb->linear_velocity : Vector2();
            float vn = (vb - a->linear_velocity).dot(c.normal);
            c.targetVn = vn < -kBounceThreshold ? -c.bounce * vn : 0.0f;
            m_contacts.push_back(c);
        }
    }
}

void PhysicsWorld::apply_impulse(SolverContact& c, float jn, float jt) {
    Vector2 t(-c.normal.y, c.normal.x);
    Vector2 p = c.normal * jn + t * jt;
    c.a->linear_velocity -= p * c.a->inv_mass();
    if (c.rb) c.rb->linear_velocity += p * c.rb->inv_mass();
}

void PhysicsWorld::warm_start() {
    for (SolverContact& c : m_contacts) {
        auto it = m_lastImpulses.find({c.a->m_physicsId, c.b->m_physicsId});
        if (it == m_lastImpulses.end()) continue;
        c.jn = it->second.jn;
        c.jt = it->second.jt;
        apply_impulse(c, c.jn, c.jt);
    }
}

void PhysicsWorld::store_impulses() {
    m_lastImpulses.clear();
    for (const SolverContact& c : m_contacts)
        m_lastImpulses[{c.a->m_physicsId, c.b->m_physicsId}] = {c.jn, c.jt};
}

void PhysicsWorld::solve_contact(SolverContact& c) {
    auto rel_vel = [&] {
        return (c.rb ? c.rb->linear_velocity : Vector2()) - c.a->linear_velocity;
    };

    float vn = rel_vel().dot(c.normal);
    float j = (c.targetVn - vn) / c.invMassSum;
    float old = c.jn;
    c.jn = std::max(old + j, 0.0f);
    apply_impulse(c, c.jn - old, 0.0f);

    Vector2 t(-c.normal.y, c.normal.x);
    float jt = -rel_vel().dot(t) / c.invMassSum;
    float maxF = c.friction * c.jn;
    float oldT = c.jt;
    c.jt = std::clamp(oldT + jt, -maxF, maxF);
    apply_impulse(c, 0.0f, c.jt - oldT);
}

void PhysicsWorld::correct_positions() {
    for (const SolverContact& c : m_contacts) {
        float amount = std::max(c.depth - kSlop, 0.0f) * kCorrection / c.invMassSum;
        Vector2 p = c.normal * amount;
        c.a->set_global_position(c.a->get_global_position() - p * c.a->inv_mass());
        if (c.rb) c.rb->set_global_position(c.rb->get_global_position() + p * c.rb->inv_mass());
    }
}

void PhysicsWorld::update_areas() {
    struct Event { Area2D* area; CollisionObject2D* body; bool entered; };
    std::vector<Event> events;
    std::vector<uint64_t> now;

    for (Area2D* area : m_areas) {
        now.clear();
        area->m_overlapping.clear();
        const Vector2 pc = area->shape_center();
        m_hash.query(area->get_aabb(), m_candidates);

        for (int idx : m_candidates) {
            CollisionObject2D* b = m_bodies[idx];
            if (b == area || !is_solid(*b) || !(area->collision_mask & b->collision_layer))
                continue;
            Manifold m;
            if (!collide(area->shape, pc, b->shape, b->shape_center(), m)) continue;
            now.push_back(b->m_physicsId);
            area->m_overlapping.push_back(b);
        }

        auto& old = area->m_overlapIds;
        for (size_t i = 0; i < now.size(); ++i)
            if (std::find(old.begin(), old.end(), now[i]) == old.end())
                events.push_back({area, area->m_overlapping[i], true});
        for (uint64_t id : old)
            if (std::find(now.begin(), now.end(), id) == now.end()) {
                auto it = m_live.find(id);   // still in the tree (e.g. disabled)
                if (it != m_live.end()) events.push_back({area, it->second, false});
            }
        old = now;
    }

    for (const Event& e : events) {
        auto& cb = e.entered ? e.area->on_body_entered : e.area->on_body_exited;
        if (cb) cb(e.body);
    }
}


bool PhysicsWorld::deepest_penetration(const CollisionObject2D& body, Contact& out) const {
    const Vector2 center = body.shape_center();
    m_hash.query(body.get_aabb(), m_candidates);
    bool found = false;
    for (int idx : m_candidates) {
        CollisionObject2D* other = m_bodies[idx];
        if (other == &body || !is_solid(*other) ||
            !(body.collision_mask & other->collision_layer))
            continue;
        Manifold m;
        if (!collide(body.shape, center, other->shape, other->shape_center(), m)) continue;
        if (!found || m.depth > out.depth) {
            out.collider = other;
            out.normal = -m.normal;
            out.depth = m.depth;
            found = true;
        }
    }
    return found;
}

bool PhysicsWorld::raycast(const Vector2& from, const Vector2& to, RaycastResult& out,
                           uint32_t mask, const CollisionObject2D* exclude) const {
    const Vector2 delta = to - from;
    AABB2 box{{std::min(from.x, to.x), std::min(from.y, to.y)},
              {std::max(from.x, to.x), std::max(from.y, to.y)}};
    m_hash.query(box, m_candidates);

    float best = 2.0f;
    for (int idx : m_candidates) {
        CollisionObject2D* o = m_bodies[idx];
        if (o == exclude || !is_solid(*o) || !(o->collision_layer & mask)) continue;
        RayHit hit;
        if (raycast_shape(from, delta, o->shape, o->shape_center(), hit) && hit.t < best) {
            best = hit.t;
            out.collider = o;
            out.position = from + delta * hit.t;
            out.normal = hit.normal;
        }
    }
    return best <= 1.0f;
}

std::vector<CollisionObject2D*> PhysicsWorld::query_point(const Vector2& p,
                                                          uint32_t mask) const {
    std::vector<CollisionObject2D*> result;
    m_hash.query({p, p}, m_candidates);
    for (int idx : m_candidates) {
        CollisionObject2D* o = m_bodies[idx];
        if ((o->collision_layer & mask) && point_in_shape(o->shape, o->shape_center(), p))
            result.push_back(o);
    }
    return result;
}

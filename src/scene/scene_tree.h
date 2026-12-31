#pragma once
#include "scene/node.h"
#include "scene/sprite2d.h"
#include "servers/rendering_server.h"
#include "physics/physics_world.h"
#include "physics/physics_debug.h"
#include <memory>

class SceneTree {
public:
    void set_root(std::unique_ptr<Node> root) {
        m_root = std::move(root);
        m_physics.sync(m_root.get());   
        if (m_root) {
            Node::MutationScope scope;
            m_root->propagate_ready();
        }
        m_physics.sync(m_root.get());
    }
    Node* get_root() const { return m_root.get(); }

    void set_paused(bool p) { m_paused = p; }
    bool is_paused() const { return m_paused; }

    PhysicsWorld& get_physics() { return m_physics; }
    bool& debug_collisions_ref() { return m_debugCollisions; }

    void process(float dt) {
        if (!m_root || m_paused) return;
        m_physics.sync(m_root.get());     
        {
            Node::MutationScope scope;
            m_root->propagate_process(dt);
        }
        m_physics.sync(m_root.get());
        {
            Node::MutationScope scope;
            m_physics.step(dt);
        }
        m_physics.sync(m_root.get());
    }

    void render(RenderingServer& rs) {
        if (m_root) draw_recursive(m_root.get(), rs);
        if (m_debugCollisions) m_debugDraw.draw(m_root.get(), rs);
        rs.flush();
    }

private:
    void draw_recursive(Node* node, RenderingServer& rs) {
        if (auto* n2d = dynamic_cast<Node2D*>(node); n2d && !n2d->is_visible()) return;
        if (auto* sprite = dynamic_cast<Sprite2D*>(node)) sprite->draw(rs);
        for (auto& c : node->get_children()) draw_recursive(c.get(), rs);
    }
    PhysicsWorld m_physics;
    PhysicsDebugDraw m_debugDraw;
    std::unique_ptr<Node> m_root;
    bool m_paused = true;
    bool m_debugCollisions = false;
};

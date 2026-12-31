#include "scene/scene_io.h"
#include "scene/sprite2d.h"
#include "physics/physics_body_2d.h"
#include "scene/scene_tree.h"
#include <cassert>
#include <memory>
#include <string>
#include <SDL2/SDL.h>

struct Remover : Node2D {
    Node* target = nullptr;
    void _process(float) override { if (target) { remove_child(target); target = nullptr; } }
};

int main(int, char**) {
    std::string error, data;
    auto root = std::make_unique<Node2D>(); root->set_name("Root");
    auto sprite = std::make_unique<Sprite2D>(); sprite->set_name("sprite");
    sprite->set_region(Rect2({0.25f, 0.5f}, {0.2f, 0.3f}));
    auto body = std::make_unique<RigidBody2D>(); body->mass = 3.5f;
    sprite->add_child(std::move(body)); root->add_child(std::move(sprite));
    assert(SceneIO::serialize(root.get(), data, error));
    auto restored = SceneIO::deserialize(data, error); assert(restored);
    auto* s = dynamic_cast<Sprite2D*>(restored->get_node("sprite")); assert(s);
    assert(s->get_region().position.x == 0.25f);
    assert(dynamic_cast<RigidBody2D*>(s->get_children()[0].get())->mass == 3.5f);
    auto starter = SceneIO::deserialize("; LOCO scene\n[node name=\"Root\" type=\"Node2D\"]\n[node name=\"Sprite2D\" type=\"Sprite2D\" parent=\"Root\"]\nposition=400,300\nsize=64,64\nmodulate=0.9,0.4,0.2,1\n", error);
    assert(starter && starter->get_node("Sprite2D"));
    assert(!SceneIO::deserialize("[node name=\"Bad\" type=\"Mystery\"]\n", error));

    SceneTree tree; auto remover = std::make_unique<Remover>();
    remover->target = remover->add_child(std::make_unique<RigidBody2D>());
    tree.set_root(std::move(remover)); tree.set_paused(false); tree.process(0.016f);
    assert(tree.get_root()->get_children().empty());

    SceneTree areaTree; auto scene = std::make_unique<Node2D>();
    auto area = std::make_unique<Area2D>(); auto* areaPtr = area.get();
    Node* target = scene->add_child(std::make_unique<StaticBody2D>());
    Node* parent = scene.get();
    areaPtr->on_body_entered = [parent, target](CollisionObject2D*) { parent->remove_child(target); };
    scene->add_child(std::move(area)); areaTree.set_root(std::move(scene));
    areaTree.set_paused(false); areaTree.process(0.016f);
    assert(areaTree.get_root()->get_children().size() == 1);
    return 0;
}

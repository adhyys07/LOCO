#include "scene/scene_io.h"
#include "scene/sprite2d.h"
#include "physics/physics_body_2d.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace {
bool write_node(const Node* node, int parent, int& next, std::ostream& out, std::string& error) {
    const std::string type = node->get_class();
    if (type != "Node2D" && type != "Sprite2D" && type != "StaticBody2D" &&
        type != "RigidBody2D" && type != "CharacterBody2D" && type != "Area2D") {
        error = "Unsupported node type: " + type;
        return false;
    }
    const int id = next++;
    out << "[node name=" << std::quoted(node->get_name()) << " type=" << std::quoted(type)
        << " parent_index=" << parent << "]\n";
    const auto* n = dynamic_cast<const Node2D*>(node);
    auto p = n->get_position(), s = n->get_scale();
    out << "position=" << p.x << ',' << p.y << "\nrotation=" << n->get_rotation()
        << "\nscale=" << s.x << ',' << s.y << "\nvisible=" << n->is_visible()
        << "\nz_index=" << n->get_z_index() << '\n';
    if (auto* sprite = dynamic_cast<const Sprite2D*>(node)) {
        auto* mutableSprite = const_cast<Sprite2D*>(sprite);
        auto size = mutableSprite->size_ref(); auto color = mutableSprite->modulate_ref();
        auto region = sprite->get_region();
        out << "size=" << size.x << ',' << size.y << "\nmodulate=" << color.r << ',' << color.g << ',' << color.b << ',' << color.a
            << "\nregion=" << region.position.x << ',' << region.position.y << ',' << region.size.x << ',' << region.size.y << '\n';
        if (sprite->get_texture() != 0) { error = "Texture assets cannot yet be saved: " + node->get_name(); return false; }
    }
    if (auto* b = dynamic_cast<const CollisionObject2D*>(node)) {
        out << "shape=" << (b->shape.type == ShapeType::Box ? 0 : 1) << "\nhalf_extents=" << b->shape.half_extents.x << ',' << b->shape.half_extents.y
            << "\nradius=" << b->shape.radius << "\nshape_offset=" << b->shape_offset.x << ',' << b->shape_offset.y
            << "\ncollision_layer=" << b->collision_layer << "\ncollision_mask=" << b->collision_mask
            << "\nfriction=" << b->friction << "\nbounce=" << b->bounce << "\ndisabled=" << b->disabled << '\n';
    }
    if (auto* b = dynamic_cast<const RigidBody2D*>(node))
        out << "mass=" << b->mass << "\ngravity_scale=" << b->gravity_scale << "\nlinear_damp=" << b->linear_damp
            << "\nlinear_velocity=" << b->linear_velocity.x << ',' << b->linear_velocity.y << '\n';
    if (auto* b = dynamic_cast<const CharacterBody2D*>(node))
        out << "velocity=" << b->velocity.x << ',' << b->velocity.y << "\nup_direction=" << b->up_direction.x << ',' << b->up_direction.y
            << "\nfloor_max_angle=" << b->floor_max_angle << "\nmax_slides=" << b->max_slides << "\npush_rigid_bodies=" << b->push_rigid_bodies << '\n';
    for (auto& child : node->get_children()) if (!write_node(child.get(), id, next, out, error)) return false;
    return true;
}
std::string attribute(const std::string& line, const char* name) {
    const std::string key = std::string(name) + "=";
    auto pos = line.find(key);
    if (pos == std::string::npos) return {};
    std::istringstream in(line.substr(pos + key.size())); std::string value;
    const bool quoted = in.peek() == '"';
    if (quoted) in >> std::quoted(value); else in >> value;
    if (!quoted && !value.empty() && value.back() == ']') value.pop_back();
    return value;
}
bool vector2(const std::string& v, Vector2& out) {
    std::istringstream in(v); char comma;
    return bool(in >> out.x >> comma >> out.y) && comma == ',';
}
template<class T> bool number(const std::string& value, T& out) { std::istringstream in(value); return bool(in >> out); }
}

bool SceneIO::serialize(const Node* root, std::string& out, std::string& error) {
    error.clear(); if (!root) { error = "Scene has no root."; return false; }
    std::ostringstream stream; stream << std::setprecision(9) << "; LOCO scene\n"; int next = 0;
    if (!write_node(root, -1, next, stream, error)) return false;
    out = stream.str(); return true;
}

std::unique_ptr<Node> SceneIO::deserialize(const std::string& data, std::string& error) {
    error.clear(); std::istringstream in(data); std::string line; std::unique_ptr<Node> root;
    std::vector<Node*> nodes; std::unordered_map<std::string, Node*> names; Node* current = nullptr;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == ';') continue;
        if (line.rfind("[node ", 0) == 0) {
            std::string name = attribute(line, "name"), type = attribute(line, "type");
            std::unique_ptr<Node> node;
            if (type == "Node2D") node = std::make_unique<Node2D>();
            else if (type == "Sprite2D") node = std::make_unique<Sprite2D>();
            else if (type == "StaticBody2D") node = std::make_unique<StaticBody2D>();
            else if (type == "RigidBody2D") node = std::make_unique<RigidBody2D>();
            else if (type == "CharacterBody2D") node = std::make_unique<CharacterBody2D>();
            else if (type == "Area2D") node = std::make_unique<Area2D>();
            else { error = "Unsupported node type at line " + std::to_string(lineNo); return nullptr; }
            node->set_name(name); current = node.get();
            std::string parentIndex = attribute(line, "parent_index"), parentName = attribute(line, "parent");
            Node* parent = nullptr;
            if (!parentIndex.empty()) { int index; if (!number(parentIndex, index) || index < -1 || index >= (int)nodes.size()) { error = "Invalid parent index"; return nullptr; } if (index >= 0) parent = nodes[index]; }
            else if (!parentName.empty()) { auto it = names.find(parentName); if (it == names.end()) { error = "Unknown parent: " + parentName; return nullptr; } parent = it->second; }
            if (parent) parent->add_child(std::move(node));
            else if (!root) root = std::move(node);
            else { error = "Multiple scene roots"; return nullptr; }
            nodes.push_back(current); names[name] = current; continue;
        }
        auto pos = line.find('='); if (!current || pos == std::string::npos) { error = "Invalid scene line " + std::to_string(lineNo); return nullptr; }
        std::string key = line.substr(0, pos), value = line.substr(pos + 1); bool ok = true;
        auto* n = static_cast<Node2D*>(current); auto* sprite = dynamic_cast<Sprite2D*>(current);
        auto* body = dynamic_cast<CollisionObject2D*>(current); auto* rigid = dynamic_cast<RigidBody2D*>(current); auto* character = dynamic_cast<CharacterBody2D*>(current);
        Vector2 v; float f; int i;
        if (key == "position") { ok = vector2(value, v); if (ok) n->set_position(v); }
        else if (key == "scale") { ok = vector2(value, v); if (ok) n->set_scale(v); }
        else if (key == "rotation") { ok = number(value, f); if (ok) n->set_rotation(f); }
        else if (key == "visible") { ok = number(value, i); if (ok) n->set_visible(i != 0); }
        else if (key == "z_index") { ok = number(value, i); if (ok) n->set_z_index(i); }
        else if (key == "size" && sprite) { ok = vector2(value, v); if (ok) sprite->set_size(v); }
        else if ((key == "modulate" || key == "region") && sprite) { std::istringstream s(value); float a,b,c,d; char x,y,z; ok = bool(s >> a >> x >> b >> y >> c >> z >> d) && x == ',' && y == ',' && z == ','; if (ok) { if (key == "modulate") sprite->set_modulate(Color(a,b,c,d)); else sprite->set_region(Rect2({a,b},{c,d})); } }
        else if (key == "shape" && body) { ok = number(value, i) && (i == 0 || i == 1); if (ok) body->shape.type = i ? ShapeType::Circle : ShapeType::Box; }
        else if (key == "half_extents" && body) ok = vector2(value, body->shape.half_extents);
        else if (key == "radius" && body) ok = number(value, body->shape.radius);
        else if (key == "shape_offset" && body) ok = vector2(value, body->shape_offset);
        else if (key == "collision_layer" && body) ok = number(value, body->collision_layer);
        else if (key == "collision_mask" && body) ok = number(value, body->collision_mask);
        else if (key == "friction" && body) ok = number(value, body->friction);
        else if (key == "bounce" && body) ok = number(value, body->bounce);
        else if (key == "disabled" && body) { ok = number(value, i); if (ok) body->disabled = i != 0; }
        else if (key == "mass" && rigid) ok = number(value, rigid->mass);
        else if (key == "gravity_scale" && rigid) ok = number(value, rigid->gravity_scale);
        else if (key == "linear_damp" && rigid) ok = number(value, rigid->linear_damp);
        else if (key == "linear_velocity" && rigid) ok = vector2(value, rigid->linear_velocity);
        else if (key == "velocity" && character) ok = vector2(value, character->velocity);
        else if (key == "up_direction" && character) ok = vector2(value, character->up_direction);
        else if (key == "floor_max_angle" && character) ok = number(value, character->floor_max_angle);
        else if (key == "max_slides" && character) ok = number(value, character->max_slides);
        else if (key == "push_rigid_bodies" && character) { ok = number(value, i); if (ok) character->push_rigid_bodies = i != 0; }
        else { error = "Unknown property at line " + std::to_string(lineNo) + ": " + key; return nullptr; }
        if (!ok) { error = "Invalid value at line " + std::to_string(lineNo); return nullptr; }
    }
    if (!root) error = "Scene has no root.";
    return root;
}
bool SceneIO::save(const Node* root, const std::string& path, std::string& error) {
    std::string data; if (!serialize(root, data, error)) return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out || !(out << data) || !out.flush()) { error = "Could not write scene: " + path; return false; }
    return true;
}
std::unique_ptr<Node> SceneIO::load(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary); if (!in) { error = "Could not open scene: " + path; return nullptr; }
    std::ostringstream data; data << in.rdbuf(); if (in.bad()) { error = "Could not read scene: " + path; return nullptr; }
    return deserialize(data.str(), error);
}

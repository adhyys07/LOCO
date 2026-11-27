#include "main/engine.h"
#include "core/project.h"
#ifdef LOCO_EDITOR_ENABLED
#include "editor/project_manager.h"
#endif
#include "scene/sprite2d.h"
#include "platform/input.h"
#include <SDL2/SDL.h>
#include <memory>

class Player : public Node2D {
public:
    const char* get_class() const override { return "Player"; }

    void _ready() override {
        auto sprite = std::make_unique<Sprite2D>();
        sprite->set_name("Sprite");
        sprite->set_size({50, 50});
        sprite->set_modulate(Color(0.9f, 0.4f, 0.2f));
        add_child(std::move(sprite));
    }
    void _process(float dt) override {
        Vector2 dir;
        if (Input::isDown(SDLK_a) || Input::isDown(SDLK_LEFT))  dir.x -= 1;
        if (Input::isDown(SDLK_d) || Input::isDown(SDLK_RIGHT)) dir.x += 1;
        if (Input::isDown(SDLK_w) || Input::isDown(SDLK_UP))    dir.y -= 1;
        if (Input::isDown(SDLK_s) || Input::isDown(SDLK_DOWN))  dir.y += 1;
        set_position(get_position() + dir.normalized() * (m_speed * dt));
    }
private:
    float m_speed = 220.0f;
};

int main(int argc, char** argv) {
    Project project;

#ifdef LOCO_EDITOR_ENABLED
    // 1. Launcher: pick or create a project.
    {
        ProjectManager pm;
        if (!pm.run(project)) return 0;   // user closed the launcher
    }
#else
    // Runtime build: no launcher, just run the game.
    project.name = "Game";
#endif

    // 2. Editor, opened on that project.
#ifdef LOCO_EDITOR_ENABLED
    const std::string title = "LOCO Editor - " + project.name;
#else
    const std::string title = project.name;
#endif
    Engine engine(title, project.window_width, project.window_height);
    if (!engine.init(true)) return 1;

#ifdef LOCO_EDITOR_ENABLED
    engine.get_editor().log("Opened project: " + project.name);
    engine.get_editor().log("Path: " + project.path);
#endif

    auto root = std::make_unique<Node2D>();
    root->set_name("Root");

    auto player = std::make_unique<Player>();
    player->set_name("Player");
    player->set_position({500, 300});

    auto orbit = std::make_unique<Sprite2D>();
    orbit->set_name("Orbiter");
    orbit->set_position({90, 0});
    orbit->set_size({24, 24});
    orbit->set_modulate(Color(0.4f, 0.8f, 0.4f));
    player->add_child(std::move(orbit));

    root->add_child(std::move(player));
    engine.get_tree().set_root(std::move(root));
    engine.run();
    return 0;
}
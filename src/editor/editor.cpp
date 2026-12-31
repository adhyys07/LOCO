#include "editor/editor.h"
#include "scene/node2d.h"
#include "scene/sprite2d.h"
#include "scene/scene_io.h"
#include "drivers/gl/framebuffer.h"

#include "imgui.h"
#include "imgui_internal.h"         
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"
#include "physics/physics_body_2d.h"

#include <SDL2/SDL.h>
#include <cstdio>
#include <cstring>
#include <functional>


static const char* kNodeTypes[] = {
    "Node2D",
    "Sprite2D",
    "StaticBody2D",
    "RigidBody2D",
    "CharacterBody2D",
    "Area2D"
};

static bool is_self_or_ancestor(const Node* ancestor, const Node* node) {
    for (const Node* n = node; n; n = n->get_parent())
        if (n == ancestor) return true;
    return false;
}

bool Editor::game_wants_keyboard() const {
    return m_initialized && m_viewportFocused &&
           !ImGui::GetIO().WantCaptureKeyboard;
}

bool Editor::init(SDL_Window* window, void* glContext) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = "loco_editor_layout.ini";   // remembers your layout

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding  = 3.0f;
    style.TabRounding    = 3.0f;
    style.WindowPadding  = ImVec2(8, 8);

    if (!ImGui_ImplSDL2_InitForOpenGL(window, glContext)) return false;
    if (!ImGui_ImplOpenGL3_Init("#version 330")) return false;

    m_initialized = true;
    log("LOCO editor ready.");
    return true;
}

void Editor::shutdown() {
    if (!m_initialized) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    m_initialized = false;
}

void Editor::process_event(const SDL_Event& e) {
    if (m_initialized) ImGui_ImplSDL2_ProcessEvent(&e);
}

void Editor::log(const std::string& msg) {
    m_log.push_back(msg);
    if (m_log.size() > 500) m_log.erase(m_log.begin());
}

Node* Editor::create_node_by_type(const char* type) {
    std::unique_ptr<Node> node;

    if (std::strcmp(type, "Sprite2D") == 0) {
        auto sprite = std::make_unique<Sprite2D>();
        sprite->set_size({64.0f, 64.0f});
        node = std::move(sprite);
    } else if (std::strcmp(type, "StaticBody2D") == 0) {
        node = std::make_unique<StaticBody2D>();
    } else if (std::strcmp(type, "RigidBody2D") == 0) {
        node = std::make_unique<RigidBody2D>();
    } else if (std::strcmp(type, "CharacterBody2D") == 0) {
        node = std::make_unique<CharacterBody2D>();
    } else if (std::strcmp(type, "Area2D") == 0) {
        node = std::make_unique<Area2D>();
    } else {
        node = std::make_unique<Node2D>();
        type = "Node2D";
    }

    node->set_name(type);
    return node.release();
}

void Editor::draw_dockspace() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##DockHost", nullptr, flags);
    ImGui::PopStyleVar(3);

    ImGuiID dockId = ImGui::GetID("LocoDockspace");
    ImGui::DockSpace(dockId, ImVec2(0, 0), ImGuiDockNodeFlags_None);

    // Build the default layout once; after that the .ini file wins.
    if (m_firstLayout) {
        m_firstLayout = false;
        if (ImGui::DockBuilderGetNode(dockId) == nullptr ||
            ImGui::DockBuilderGetNode(dockId)->IsEmpty()) {
            ImGui::DockBuilderRemoveNode(dockId);
            ImGui::DockBuilderAddNode(dockId, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockId, vp->WorkSize);

            ImGuiID center = dockId;
            ImGuiID left   = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left,  0.20f, nullptr, &center);
            ImGuiID right  = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.25f, nullptr, &center);
            ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down,  0.25f, nullptr, &center);
            ImGuiID top    = ImGui::DockBuilderSplitNode(center, ImGuiDir_Up,    0.08f, nullptr, &center);

            ImGui::DockBuilderDockWindow("Scene",     left);
            ImGui::DockBuilderDockWindow("Inspector", right);
            ImGui::DockBuilderDockWindow("Output",    bottom);
            ImGui::DockBuilderDockWindow("Toolbar",   top);
            ImGui::DockBuilderDockWindow("Viewport",  center);
            ImGui::DockBuilderFinish(dockId);
        }
    }
    ImGui::End();
}

void Editor::draw_menu_bar(SceneTree& tree) {
    if (!ImGui::BeginMainMenuBar()) return;

    if (ImGui::BeginMenu("Scene")) {
        if (ImGui::MenuItem("New Root Node2D", nullptr, false, !m_hasPlaySnapshot)) {
            auto root = std::make_unique<Node2D>();
            root->set_name("Root");
            // Every Node* we hold points into the old tree, which dies here.
            m_pendingDelete = m_pendingDuplicate = m_addChildTarget = nullptr;
            tree.set_root(std::move(root));
            m_selected = tree.get_root();
            log("New scene created.");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Save Scene", nullptr, false, !m_scenePath.empty() && !m_hasPlaySnapshot)) {
            std::string error;
            if (SceneIO::save(tree.get_root(), m_scenePath, error)) log("Scene saved: " + m_scenePath);
            else log("Save failed: " + error);
        }
        if (ImGui::MenuItem("Open Scene", nullptr, false, !m_scenePath.empty() && !m_hasPlaySnapshot)) {
            std::string error;
            auto root = SceneIO::load(m_scenePath, error);
            if (root) {
                m_pendingDelete = m_pendingDuplicate = m_addChildTarget = m_selected = nullptr;
                tree.set_root(std::move(root));
                m_selected = tree.get_root();
                log("Scene opened: " + m_scenePath);
            } else log("Open failed: " + error);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Node")) {
        bool has = m_selected != nullptr;
        if (ImGui::MenuItem("Add Child Node...", "Ctrl+A", false, has)) {
            m_addChildTarget = m_selected;
            m_openAddDialog = true;
        }
        if (ImGui::MenuItem("Delete Node", "Del", false,
                            has && m_selected->get_parent())) {
            m_pendingDelete = m_selected;
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("ImGui Demo", nullptr, &m_showDemo);
        if (ImGui::MenuItem("Reset Layout")) {
            m_firstLayout = true;
            log("Layout reset.");
        }
        ImGui::EndMenu();
    }

    char fps[64];
    std::snprintf(fps, sizeof(fps), "%.1f FPS", ImGui::GetIO().Framerate);
    float w = ImGui::CalcTextSize(fps).x;
    ImGui::SameLine(ImGui::GetWindowWidth() - w - 20.0f);
    ImGui::TextUnformatted(fps);

    ImGui::EndMainMenuBar();
}

void Editor::draw_toolbar(SceneTree& tree) {
    ImGui::Begin("Toolbar");
    bool paused = tree.is_paused();
    if (ImGui::Button(paused ? "> Play" : "|| Pause", ImVec2(90, 0))) {
        if (paused && !m_hasPlaySnapshot) {
            std::string error;
            if (SceneIO::serialize(tree.get_root(), m_playSnapshot, error)) m_hasPlaySnapshot = true;
            else log("Cannot play: " + error);
        }
        if (!paused || m_hasPlaySnapshot) {
            tree.set_paused(!paused);
            log(paused ? "Playing." : "Paused.");
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop", ImVec2(70, 0))) {
        tree.set_paused(true);
        if (m_hasPlaySnapshot) {
            std::string error;
            auto root = SceneIO::deserialize(m_playSnapshot, error);
            if (root) {
                m_pendingDelete = m_pendingDuplicate = m_addChildTarget = m_selected = nullptr;
                tree.set_root(std::move(root));
                m_selected = tree.get_root();
                m_hasPlaySnapshot = false;
                m_playSnapshot.clear();
                log("Stopped; scene restored.");
            } else log("Could not restore scene: " + error);
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::Text("%s", paused ? "Editing" : "Running");
    ImGui::End();
}

void Editor::draw_tree_node(Node* node) {
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow |
                               ImGuiTreeNodeFlags_SpanAvailWidth |
                               ImGuiTreeNodeFlags_DefaultOpen;
    if (node->get_children().empty()) flags |= ImGuiTreeNodeFlags_Leaf;
    if (node == m_selected)           flags |= ImGuiTreeNodeFlags_Selected;

    ImGui::PushID((void*)node);
    bool open = ImGui::TreeNodeEx((void*)node, flags, "%s", node->get_name().c_str());

    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) m_selected = node;

    ImGui::SameLine();
    ImGui::TextDisabled("(%s)", node->get_class());

    if (ImGui::BeginPopupContextItem("node_ctx")) {
        m_selected = node;  
        if (ImGui::MenuItem("Add Child Node...")) {
            m_addChildTarget = node;
            m_openAddDialog = true;
        }
        if (ImGui::MenuItem("Duplicate", nullptr, false, node->get_parent() != nullptr)) {
            // Deferred: adding to the parent now would reallocate the very
            // children vector our caller is iterating.
            m_pendingDuplicate = node;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete", nullptr, false, node->get_parent() != nullptr)) {
            m_pendingDelete = node;
        }
        ImGui::EndPopup();
    }

    if (open) {
        for (auto& child : node->get_children()) draw_tree_node(child.get());
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void Editor::draw_scene_panel(SceneTree& tree) {
    ImGui::Begin("Scene");

    if (ImGui::Button("+ Add Node", ImVec2(-1, 0))) {
        m_addChildTarget = m_selected ? m_selected : tree.get_root();
        m_openAddDialog = true;
    }
    ImGui::Separator();

    if (Node* root = tree.get_root()) {
        draw_tree_node(root);
    } else {
        ImGui::TextDisabled("No scene. Scene > New Root Node2D");
    }
    ImGui::End();

    apply_pending_edits();
}

void Editor::duplicate_node(Node* node) {
    if (!node || !node->get_parent()) {
        return;
    }

    Node* parent = node->get_parent();

    std::function<std::unique_ptr<Node>(Node*)> clone_subtree;

    clone_subtree = [&](Node* source) -> std::unique_ptr<Node> {
        if (!source) {
            return nullptr;
        }

        const char* type = source->get_class();

        const bool supported =
            std::strcmp(type, "Node2D") == 0 ||
            std::strcmp(type, "Sprite2D") == 0 ||
            std::strcmp(type, "StaticBody2D") == 0 ||
            std::strcmp(type, "RigidBody2D") == 0 ||
            std::strcmp(type, "CharacterBody2D") == 0 ||
            std::strcmp(type, "Area2D") == 0;

        if (!supported) {
            return nullptr;
        }

        std::unique_ptr<Node> copy(create_node_by_type(type));
        copy->set_name(source->get_name());

        auto* source2D = dynamic_cast<Node2D*>(source);
        auto* copy2D = dynamic_cast<Node2D*>(copy.get());

        if (source2D && copy2D) {
            copy2D->set_position(source2D->get_position());
            copy2D->set_rotation(source2D->get_rotation());
            copy2D->set_scale(source2D->get_scale());
            copy2D->set_visible(source2D->is_visible());
            copy2D->set_z_index(source2D->get_z_index());
        }

        auto* sourceSprite = dynamic_cast<Sprite2D*>(source);
        auto* copySprite = dynamic_cast<Sprite2D*>(copy.get());

        if (sourceSprite && copySprite) {
            copySprite->set_size(sourceSprite->size_ref());
            copySprite->set_modulate(sourceSprite->modulate_ref());
            copySprite->set_texture(sourceSprite->get_texture());
            copySprite->set_region(sourceSprite->get_region());
        }

        auto* sourceBody = dynamic_cast<CollisionObject2D*>(source);
        auto* copyBody = dynamic_cast<CollisionObject2D*>(copy.get());

        if (sourceBody && copyBody) {
            copyBody->shape = sourceBody->shape;
            copyBody->shape_offset = sourceBody->shape_offset;
            copyBody->collision_layer = sourceBody->collision_layer;
            copyBody->collision_mask = sourceBody->collision_mask;
            copyBody->friction = sourceBody->friction;
            copyBody->bounce = sourceBody->bounce;
            copyBody->disabled = sourceBody->disabled;
        }

        auto* sourceRigid = dynamic_cast<RigidBody2D*>(source);
        auto* copyRigid = dynamic_cast<RigidBody2D*>(copy.get());

        if (sourceRigid && copyRigid) {
            copyRigid->mass = sourceRigid->mass;
            copyRigid->gravity_scale = sourceRigid->gravity_scale;
            copyRigid->linear_damp = sourceRigid->linear_damp;
            copyRigid->linear_velocity = sourceRigid->linear_velocity;
        }

        auto* sourceCharacter = dynamic_cast<CharacterBody2D*>(source);
        auto* copyCharacter = dynamic_cast<CharacterBody2D*>(copy.get());

        if (sourceCharacter && copyCharacter) {
            copyCharacter->velocity = sourceCharacter->velocity;
            copyCharacter->up_direction = sourceCharacter->up_direction;
            copyCharacter->floor_max_angle =
                sourceCharacter->floor_max_angle;
            copyCharacter->max_slides = sourceCharacter->max_slides;
            copyCharacter->push_rigid_bodies =
                sourceCharacter->push_rigid_bodies;
        }

        for (const auto& child : source->get_children()) {
            auto childCopy = clone_subtree(child.get());

            if (!childCopy) {
                return nullptr;
            }

            copy->add_child(std::move(childCopy));
        }

        return copy;
    };

    std::unique_ptr<Node> copy = clone_subtree(node);

    if (!copy) {
        log("Duplicate failed: the subtree contains an unsupported node type.");
        return;
    }

    copy->set_name(node->get_name() + "_copy");

    if (auto* copy2D = dynamic_cast<Node2D*>(copy.get())) {
        copy2D->set_position(
            copy2D->get_position() + Vector2(20.0f, 20.0f)
        );
    }

    m_selected = parent->add_child(std::move(copy));
    log("Duplicated node and its children.");
}

void Editor::apply_pending_edits() {
    if (m_pendingDuplicate) {
        duplicate_node(m_pendingDuplicate);
        m_pendingDuplicate = nullptr;
    }
    if (m_pendingDelete) {
        Node* doomed = m_pendingDelete;
        m_pendingDelete = nullptr;
        Node* parent = doomed->get_parent();
        if (!parent) return;

        // Anything we point at inside the doomed subtree is about to dangle.
        if (is_self_or_ancestor(doomed, m_selected))       m_selected = parent;
        if (is_self_or_ancestor(doomed, m_addChildTarget)) m_addChildTarget = nullptr;

        log("Deleted " + doomed->get_name());
        parent->remove_child(doomed);
    }
}

void Editor::draw_add_node_dialog() {
    if (m_openAddDialog) {
        ImGui::OpenPopup("Create New Node");
        m_openAddDialog = false;
    }

    ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Create New Node", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextDisabled("Parent: %s",
        m_addChildTarget ? m_addChildTarget->get_name().c_str() : "(none)");
    ImGui::Separator();

    for (int i = 0; i < IM_ARRAYSIZE(kNodeTypes); ++i) {
        if (ImGui::Selectable(kNodeTypes[i], m_addTypeIndex == i))
            m_addTypeIndex = i;
    }

    ImGui::Separator();
    if (ImGui::Button("Create", ImVec2(140, 0)) && m_addChildTarget) {
        Node* n = create_node_by_type(kNodeTypes[m_addTypeIndex]);
        m_selected = m_addChildTarget->add_child(std::unique_ptr<Node>(n));
        log(std::string("Added ") + kNodeTypes[m_addTypeIndex]);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(140, 0))) ImGui::CloseCurrentPopup();

    ImGui::EndPopup();
}


void Editor::draw_inspector_panel() {
    ImGui::Begin("Inspector");

    if (!m_selected) {
        ImGui::TextDisabled("Select a node in the Scene panel.");
        ImGui::End();
        return;
    }

    ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f), "%s", m_selected->get_class());
    ImGui::Separator();

    char nameBuf[128];
    std::snprintf(nameBuf, sizeof(nameBuf), "%s", m_selected->get_name().c_str());
    if (ImGui::InputText("Name", nameBuf, sizeof(nameBuf)))
        m_selected->set_name(nameBuf);

    if (auto* n2d = dynamic_cast<Node2D*>(m_selected)) {
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat2("Position", &n2d->position_ref().x, 1.0f);
            float deg = n2d->get_rotation() * 57.2957795f;
            if (ImGui::DragFloat("Rotation", &deg, 0.5f))
                n2d->set_rotation(deg / 57.2957795f);
            ImGui::DragFloat2("Scale", &n2d->scale_ref().x, 0.01f, 0.01f, 100.0f);
        }
        if (ImGui::CollapsingHeader("Visibility", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Visible", &n2d->visible_ref());
            ImGui::DragInt("Z Index", &n2d->z_index_ref(), 1, -100, 100);
        }
    }

    if (auto* sprite = dynamic_cast<Sprite2D*>(m_selected)) {
        if (ImGui::CollapsingHeader("Sprite2D", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::DragFloat2("Size", &sprite->size_ref().x, 1.0f, 1.0f, 4096.0f);
            ImGui::ColorEdit4("Modulate", &sprite->modulate_ref().r);
        }
    }

    if (auto* body = dynamic_cast<CollisionObject2D*>(m_selected)) {
        if (ImGui::CollapsingHeader(
                "Collision",
                ImGuiTreeNodeFlags_DefaultOpen)) {

            ImGui::Checkbox("Disabled", &body->disabled);

            const char* shapeTypes[] = {
                "Box",
                "Circle"
            };

            int shapeType = body->shape.type == ShapeType::Box ? 0 : 1;

            if (ImGui::Combo(
                    "Shape",
                    &shapeType,
                    shapeTypes,
                    IM_ARRAYSIZE(shapeTypes))) {
                body->shape.type =
                    shapeType == 0 ? ShapeType::Box : ShapeType::Circle;
            }

            ImGui::DragFloat2(
                "Shape Offset",
                &body->shape_offset.x,
                1.0f
            );

            if (body->shape.type == ShapeType::Box) {
                ImGui::DragFloat2(
                    "Half Extents",
                    &body->shape.half_extents.x,
                    0.5f,
                    0.01f,
                    4096.0f
                );
            } else {
                ImGui::DragFloat(
                    "Radius",
                    &body->shape.radius,
                    0.5f,
                    0.01f,
                    4096.0f
                );
            }

            ImGui::InputScalar(
                "Collision Layer",
                ImGuiDataType_U32,
                &body->collision_layer
            );

            ImGui::InputScalar(
                "Collision Mask",
                ImGuiDataType_U32,
                &body->collision_mask
            );

            ImGui::DragFloat(
                "Friction",
                &body->friction,
                0.01f,
                0.0f,
                1.0f
            );

            ImGui::DragFloat(
                "Bounce",
                &body->bounce,
                0.01f,
                0.0f,
                1.0f
            );
        }
    }

    if (auto* rigid = dynamic_cast<RigidBody2D*>(m_selected)) {
        if (ImGui::CollapsingHeader(
                "Rigid Body",
                ImGuiTreeNodeFlags_DefaultOpen)) {

            ImGui::DragFloat(
                "Mass",
                &rigid->mass,
                0.1f,
                0.0f,
                10000.0f
            );

            ImGui::DragFloat(
                "Gravity Scale",
                &rigid->gravity_scale,
                0.01f,
                -10.0f,
                10.0f
            );

            ImGui::DragFloat(
                "Linear Damp",
                &rigid->linear_damp,
                0.01f,
                0.0f,
                100.0f
            );

            ImGui::DragFloat2(
                "Linear Velocity",
                &rigid->linear_velocity.x,
                1.0f
            );
        }
    }

    if (auto* character = dynamic_cast<CharacterBody2D*>(m_selected)) {
        if (ImGui::CollapsingHeader(
                "Character Body",
                ImGuiTreeNodeFlags_DefaultOpen)) {

            ImGui::DragFloat2(
                "Velocity",
                &character->velocity.x,
                1.0f
            );

            ImGui::DragFloat2(
                "Up Direction",
                &character->up_direction.x,
                0.01f,
                -1.0f,
                1.0f
            );

            float angleDegrees =
                character->floor_max_angle * 57.2957795f;

            if (ImGui::DragFloat(
                    "Floor Max Angle",
                    &angleDegrees,
                    0.5f,
                    0.0f,
                    90.0f)) {
                character->floor_max_angle =
                    angleDegrees / 57.2957795f;
            }

            ImGui::DragInt(
                "Max Slides",
                &character->max_slides,
                1.0f,
                1,
                32
            );

            ImGui::Checkbox(
                "Push Rigid Bodies",
                &character->push_rigid_bodies
            );
        }
    }

    ImGui::End();
}

void Editor::draw_viewport_panel(Framebuffer& fb) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Viewport");

    ImVec2 avail = ImGui::GetContentRegionAvail();
    m_viewportW = (int)avail.x > 0 ? (int)avail.x : 1;
    m_viewportH = (int)avail.y > 0 ? (int)avail.y : 1;
    m_viewportHovered = ImGui::IsWindowHovered();
    m_viewportFocused = ImGui::IsWindowFocused();

    ImGui::Image((ImTextureID)(intptr_t)fb.color_texture(),
                 ImVec2((float)m_viewportW, (float)m_viewportH),
                 ImVec2(0, 1), ImVec2(1, 0));

    ImGui::End();
    ImGui::PopStyleVar();
}

void Editor::draw_output_panel() {
    ImGui::Begin("Output");
    if (ImGui::SmallButton("Clear")) m_log.clear();
    ImGui::Separator();
    ImGui::BeginChild("log_scroll");
    for (const std::string& line : m_log)
        ImGui::TextUnformatted(line.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f)
        ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
    ImGui::End();
}

void Editor::draw(SceneTree& tree, Framebuffer& fb) {
    if (!m_initialized) return;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    draw_menu_bar(tree);
    draw_dockspace();
    draw_toolbar(tree);
    draw_scene_panel(tree);
    draw_inspector_panel();
    draw_viewport_panel(fb);
    draw_output_panel();
    draw_add_node_dialog();

    if (m_showDemo) ImGui::ShowDemoWindow(&m_showDemo);

    ImGui::Render();
}

void Editor::render() {
    if (!m_initialized) return;
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

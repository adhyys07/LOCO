#include "editor/project_manager.h"

#include "imgui.h"
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"

#include <SDL2/SDL.h>
#include <GL/glew.h>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>

namespace fs = std::filesystem;

static std::string format_time(long long t) {
    if (t <= 0) return "never";
    std::time_t tt = (std::time_t)t;
    char buf[64];
    std::tm* lt = std::localtime(&tt);
    if (!lt) return "unknown";
    std::strftime(buf, sizeof(buf), "%d %b %Y  %H:%M", lt);
    return buf;
}

void ProjectManager::apply_theme() {
    switch (m_data.settings().theme) {
        case 1:  ImGui::StyleColorsLight(); break;
        case 2:  ImGui::StyleColorsClassic(); break;
        default: ImGui::StyleColorsDark(); break;
    }
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 6.0f;
    s.FrameRounding  = 4.0f;
    s.ChildRounding  = 6.0f;
    s.FramePadding   = ImVec2(8, 6);
    s.ItemSpacing    = ImVec2(8, 8);
}

bool ProjectManager::run(Project& out, bool force_project_manager) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return false;

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    const int W = 900, H = 560;
    SDL_Window* win = SDL_CreateWindow("LOCO - Project Manager",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, SDL_WINDOW_OPENGL);
    if (!win) return false;

    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    SDL_GL_SetSwapInterval(1);
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) return false;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplSDL2_InitForOpenGL(win, ctx);
    ImGui_ImplOpenGL3_Init("#version 330");

    m_data.load_config();
    apply_theme();
    ImGui::GetIO().FontGlobalScale = m_data.settings().font_scale;

    if (m_newPath[0] == '\0') {
        std::string home;
#ifdef _WIN32
        const char* up = std::getenv("USERPROFILE");
        home = up ? up : "C:\\";
#else
        const char* hp = std::getenv("HOME");
        home = hp ? hp : "/";
#endif
        std::snprintf(m_newPath, sizeof(m_newPath), "%s", home.c_str());
    }

    bool result = false;

    if (!force_project_manager && m_data.settings().restore_last_project &&
        !m_data.projects().empty()) {

        out = m_data.projects().front();
        m_data.touch(0);

        result = true;
        m_quit = true;
    }

    while (!m_quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL2_ProcessEvent(&e);
            if (e.type == SDL_QUIT) m_quit = true;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("##launcher", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoBringToFrontOnFocus);

        draw_sidebar();
        ImGui::SameLine();

        ImGui::BeginChild("content", ImVec2(0, 0), false);
        if (m_tab == 0) draw_projects_tab();
        else            draw_settings_tab();
        ImGui::EndChild();

        draw_new_project_dialog();
        draw_import_dialog();

        ImGui::End();
        ImGui::Render();

        int dw, dh;
        SDL_GL_GetDrawableSize(win, &dw, &dh);
        glViewport(0, 0, dw, dh);
        glClearColor(0.07f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(win);

        if (m_shouldOpen && m_selected >= 0 &&
            m_selected < (int)m_data.projects().size()) {
            // Copy first: touch() re-sorts the list, so the index goes stale.
            out = m_data.projects()[(size_t)m_selected];
            m_data.touch((size_t)m_selected);
            result = true;
            m_quit = true;
        }
        m_shouldOpen = false;   // never let a stale request fire later
    }

    m_data.save_config();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    return result;
}

int ProjectManager::index_of(const std::string& path) {
    auto& list = m_data.projects();
    for (int i = 0; i < (int)list.size(); ++i)
        if (list[i].path == path) return i;
    return -1;
}

void ProjectManager::draw_sidebar() {
    ImGui::BeginChild("sidebar", ImVec2(180, 0), true);

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.75f, 1.0f, 1.0f));
    ImGui::SetWindowFontScale(1.6f);
    ImGui::TextUnformatted("LOCO");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();
    ImGui::TextDisabled("2D Game Engine");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Selectable("  Projects", m_tab == 0, 0, ImVec2(0, 28))) m_tab = 0;
    if (ImGui::Selectable("  Settings", m_tab == 1, 0, ImVec2(0, 28))) m_tab = 1;

    float btnBlock = 78.0f;
    float remaining = ImGui::GetContentRegionAvail().y - btnBlock;
    if (remaining > 0) ImGui::Dummy(ImVec2(0, remaining));

    if (ImGui::Button("New Project", ImVec2(-1, 32))) {
        m_error.clear();
        m_openNewDialog = true;
    }
    if (ImGui::Button("Import...", ImVec2(-1, 32))) {
        m_error.clear();
        m_openImportDialog = true;
    }

    ImGui::EndChild();
}

void ProjectManager::draw_projects_tab() {
    ImGui::SetWindowFontScale(1.3f);
    ImGui::TextUnformatted("Projects");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();
    ImGui::Spacing();

    auto& list = m_data.projects();
    if (list.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("No projects yet.");
        ImGui::TextDisabled("Use \"New Project\" to create one,");
        ImGui::TextDisabled("or \"Import...\" to add an existing folder.");
        return;
    }

    ImGui::BeginChild("plist", ImVec2(0, -44), false);
    for (int i = 0; i < (int)list.size(); ++i) {
        Project& p = list[i];
        ImGui::PushID(i);

        bool selected = (m_selected == i);
        if (ImGui::Selectable("##row", selected, ImGuiSelectableFlags_AllowDoubleClick,
                              ImVec2(0, 52))) {
            m_selected = i;
            if (ImGui::IsMouseDoubleClicked(0)) m_shouldOpen = true;
        }

        // Draw the row contents over the selectable.
        ImGui::SameLine(12.0f);
        ImGui::BeginGroup();
        ImGui::TextUnformatted(p.name.c_str());
        ImGui::TextDisabled("%s", p.path.c_str());
        ImGui::EndGroup();

        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 120.0f);
        ImGui::TextDisabled("%s", format_time(p.last_opened).c_str());

        if (ImGui::BeginPopupContextItem("proj_ctx")) {
            m_selected = i;
            if (ImGui::MenuItem("Open")) m_shouldOpen = true;
            if (ImGui::MenuItem("Remove from list")) {
                m_data.remove_at((size_t)i);
                m_selected = -1;
                ImGui::EndPopup();
                ImGui::PopID();
                break;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::Separator();
    bool has = (m_selected >= 0 && m_selected < (int)list.size());
    if (!has) ImGui::BeginDisabled();
    if (ImGui::Button("Open Project", ImVec2(160, 32))) m_shouldOpen = true;
    if (!has) ImGui::EndDisabled();

    ImGui::SameLine();
    if (has) ImGui::TextDisabled("Opens %s", list[m_selected].name.c_str());
    else     ImGui::TextDisabled("Select a project above");
}

void ProjectManager::draw_settings_tab() {
    ImGui::SetWindowFontScale(1.3f);
    ImGui::TextUnformatted("Editor Settings");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();
    ImGui::Spacing();

    EditorSettings& s = m_data.settings();

    ImGui::TextUnformatted("Appearance");
    ImGui::Spacing();
    const char* themes[] = { "Dark", "Light", "Classic" };
    if (ImGui::Combo("Theme", &s.theme, themes, IM_ARRAYSIZE(themes)))
        apply_theme();

    if (ImGui::SliderFloat("Font scale", &s.font_scale, 0.75f, 2.0f, "%.2f"))
        ImGui::GetIO().FontGlobalScale = s.font_scale;

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted("Startup");
    ImGui::Spacing();
    ImGui::Checkbox("Reopen last project on launch", &s.restore_last_project);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted("Storage");
    ImGui::Spacing();
    ImGui::TextDisabled("Config: %s", m_data.config_dir().c_str());
    ImGui::TextDisabled("Settings save automatically on exit.");
}

void ProjectManager::draw_new_project_dialog() {
    if (m_openNewDialog) { ImGui::OpenPopup("New Project"); m_openNewDialog = false; }

    ImGui::SetNextWindowSize(ImVec2(520, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("New Project", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::InputText("Project name", m_newName, sizeof(m_newName));
    ImGui::InputText("Location", m_newPath, sizeof(m_newPath));
    ImGui::TextDisabled("Creates: %s%c%s", m_newPath,
                        (char)fs::path::preferred_separator, m_newName);

    ImGui::Spacing();
    ImGui::Checkbox("Include a demo sprite in the starter scene", &m_newWithDemo);

    if (!m_error.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", m_error.c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Button("Create", ImVec2(160, 32))) {
        Project created;
        if (m_data.create_project(m_newName, m_newPath, m_newWithDemo,
                                  m_error, created)) {
            m_error.clear();
            m_selected = index_of(created.path);
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120, 32))) {
        m_error.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void ProjectManager::draw_import_dialog() {
    if (m_openImportDialog) { ImGui::OpenPopup("Import Project"); m_openImportDialog = false; }

    ImGui::SetNextWindowSize(ImVec2(520, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Import Project", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextDisabled("Folder containing a project.loco file:");
    ImGui::InputText("##importpath", m_importPath, sizeof(m_importPath));

    if (!m_error.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", m_error.c_str());
    }

    ImGui::Spacing();
    if (ImGui::Button("Import", ImVec2(160, 32))) {
        if (m_data.add_existing(m_importPath, m_error)) {
            m_error.clear();
            m_selected = index_of(m_importPath);
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(120, 32))) {
        m_error.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

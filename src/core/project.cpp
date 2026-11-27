#include "core/project.h"

#include <SDL2/SDL.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static void parse_kv(const std::string& line, std::string& key, std::string& val) {
    size_t eq = line.find('=');
    if (eq == std::string::npos) { key.clear(); val.clear(); return; }
    key = line.substr(0, eq);
    val = line.substr(eq + 1);
    while (!key.empty() && (key.back() == ' ' || key.back() == '\r')) key.pop_back();
    while (!val.empty() && (val.back() == ' ' || val.back() == '\r')) val.pop_back();
    while (!val.empty() && val.front() == ' ') val.erase(val.begin());
}

static long long now_seconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

bool ProjectManagerData::write_project_file(const Project& p) {
    std::error_code ec;
    fs::create_directories(p.path, ec);
    std::ofstream f(fs::path(p.path) / "project.loco");
    if (!f) return false;
    f << "; LOCO project file\n";
    f << "name=" << p.name << "\n";
    f << "main_scene=" << p.main_scene << "\n";
    f << "window_width=" << p.window_width << "\n";
    f << "window_height=" << p.window_height << "\n";
    f << "vsync=" << (p.vsync ? 1 : 0) << "\n";
    return true;
}

bool ProjectManagerData::read_project_file(const std::string& folder, Project& out) {
    std::ifstream f(fs::path(folder) / "project.loco");
    if (!f) return false;
    out.path = folder;
    std::string line, k, v;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == ';') continue;
        parse_kv(line, k, v);
        if (k == "name")               out.name = v;
        else if (k == "main_scene")    out.main_scene = v;
        else if (k == "window_width")  out.window_width = std::atoi(v.c_str());
        else if (k == "window_height") out.window_height = std::atoi(v.c_str());
        else if (k == "vsync")         out.vsync = (std::atoi(v.c_str()) != 0);
    }
    return true;
}

bool ProjectManagerData::load_config() {
    if (m_configDir.empty()) {
        char* pref = SDL_GetPrefPath("LOCO", "Editor");
        if (pref) { m_configDir = pref; SDL_free(pref); }
        else m_configDir = "./";
    }

    std::ifstream f(fs::path(m_configDir) / "editor.cfg");
    if (!f) return false;

    std::string line, k, v;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == ';') continue;
        parse_kv(line, k, v);
        if (k == "theme")             m_settings.theme = std::atoi(v.c_str());
        else if (k == "font_scale")   m_settings.font_scale = (float)std::atof(v.c_str());
        else if (k == "restore_last") m_settings.restore_last_project = (std::atoi(v.c_str()) != 0);
        else if (k == "project") {
            // project=<last_opened>|<folder>
            size_t bar = v.find('|');
            if (bar == std::string::npos) continue;
            Project p;
            long long t = std::atoll(v.substr(0, bar).c_str());
            std::string folder = v.substr(bar + 1);
            if (read_project_file(folder, p)) {
                p.last_opened = t;
                m_projects.push_back(p);
            }
        }
    }
    sort_recent();
    return true;
}

bool ProjectManagerData::save_config() const {
    std::error_code ec;
    fs::create_directories(m_configDir, ec);
    std::ofstream f(fs::path(m_configDir) / "editor.cfg");
    if (!f) return false;
    f << "; LOCO editor config\n";
    f << "theme=" << m_settings.theme << "\n";
    f << "font_scale=" << m_settings.font_scale << "\n";
    f << "restore_last=" << (m_settings.restore_last_project ? 1 : 0) << "\n";
    for (const Project& p : m_projects)
        f << "project=" << p.last_opened << "|" << p.path << "\n";
    return true;
}

void ProjectManagerData::sort_recent() {
    std::stable_sort(m_projects.begin(), m_projects.end(),
        [](const Project& a, const Project& b) { return a.last_opened > b.last_opened; });
}

bool ProjectManagerData::create_project(const std::string& name,
                                        const std::string& parent_dir,
                                        bool with_demo_scene,
                                        std::string& error_out,
                                        Project& created_out) {
    if (name.empty())       { error_out = "Project name is empty."; return false; }
    if (parent_dir.empty()) { error_out = "Location is empty."; return false; }

    fs::path root = fs::path(parent_dir) / name;
    std::error_code ec;

    if (fs::exists(root / "project.loco")) {
        error_out = "A project already exists in that folder.";
        return false;
    }
    if (!fs::create_directories(root, ec) && !fs::exists(root)) {
        error_out = "Could not create folder: " + ec.message();
        return false;
    }
    fs::create_directories(root / "scenes", ec);
    fs::create_directories(root / "assets", ec);

    Project p;
    p.name = name;
    p.path = root.string();
    p.main_scene = "scenes/main.loco";
    p.last_opened = now_seconds();
    if (!write_project_file(p)) {
        error_out = "Could not write project.loco.";
        return false;
    }

    // Placeholder scene file. Real serialization lands with the
    // property system; until then this just records the intent.
    std::ofstream scene(root / "scenes" / "main.loco");
    if (scene) {
        scene << "; LOCO scene\n[node name=\"Root\" type=\"Node2D\"]\n";
        if (with_demo_scene) {
            scene << "[node name=\"Sprite2D\" type=\"Sprite2D\" parent=\"Root\"]\n";
            scene << "position=400,300\nsize=64,64\nmodulate=0.9,0.4,0.2,1\n";
        }
    }

    m_projects.push_back(p);
    sort_recent();
    created_out = p;
    return true;
}

bool ProjectManagerData::add_existing(const std::string& folder, std::string& error_out) {
    Project p;
    if (!read_project_file(folder, p)) {
        error_out = "No project.loco found in that folder.";
        return false;
    }
    for (const Project& e : m_projects) {
        if (e.path == p.path) { error_out = "Already in the list."; return false; }
    }
    p.last_opened = now_seconds();
    m_projects.push_back(p);
    sort_recent();
    return true;
}

void ProjectManagerData::remove_at(size_t index) {
    if (index < m_projects.size()) m_projects.erase(m_projects.begin() + index);
}

void ProjectManagerData::touch(size_t index) {
    if (index >= m_projects.size()) return;
    m_projects[index].last_opened = now_seconds();
    sort_recent();
}
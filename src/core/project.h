#pragma once
#include <string>
#include <vector>

struct Project {
	std::string name = "Untitled";
    std::string path;                 // folder containing project.loco
    std::string main_scene = "scenes/main.loco";
    int  window_width  = 1280;
    int  window_height = 720;
    bool vsync = true;
    long long last_opened = 0;
};

struct EditorSettings {
    int theme = 0;
    float font_scale = 1.0f;
    bool restore_last_project = false;
};

class ProjectManagerData {
public:
    bool load_config();               
    bool save_config() const;

    static bool write_project_file(const Project& p);
    static bool read_project_file(const std::string& folder, Project& out);

    bool create_project(const std::string& name,
                        const std::string& parent_dir,
                        bool with_demo_scene,
                        std::string& error_out,
                        Project& created_out);

    bool add_existing(const std::string& folder, std::string& error_out);
    void remove_at(size_t index);
    void touch(size_t index);         

    std::vector<Project>& projects() { return m_projects; }
    EditorSettings& settings() { return m_settings; }
    const std::string& config_dir() const { return m_configDir; }

private:
    void sort_recent();
    std::vector<Project> m_projects;
    EditorSettings m_settings;
    std::string m_configDir;
};
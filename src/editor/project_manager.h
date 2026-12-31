#pragma once
#include "core/project.h"
#include <string>

class ProjectManager {
public:
	bool run(Project& out, bool force_project_manager = false);

private:
    void draw_sidebar();
    void draw_projects_tab();
    void draw_settings_tab();
    void draw_new_project_dialog();
    void draw_import_dialog();
    void apply_theme();
    int  index_of(const std::string& path);   // -1 if not in the list

    ProjectManagerData m_data;
    int  m_tab = 0;                    // 0 Projects, 1 Settings
    int  m_selected = -1;
    bool m_openNewDialog = false;
    bool m_openImportDialog = false;
    bool m_shouldOpen = false;         // user hit Open / double-clicked
    bool m_quit = false;

    char m_newName[128] = "My Game";
    char m_newPath[512] = "";
    bool m_newWithDemo = true;
    char m_importPath[512] = "";
    std::string m_error;
};

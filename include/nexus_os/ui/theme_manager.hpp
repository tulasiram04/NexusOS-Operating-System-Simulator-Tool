#ifndef NEXUS_OS_THEME_MANAGER_HPP
#define NEXUS_OS_THEME_MANAGER_HPP

#include <string>
#include <unordered_map>
#include <vector>

namespace nexus_os::ui {

struct Theme {
    std::string name;
    std::string header_border;
    std::string panel_border;
    std::string text_normal;
    std::string text_accent;
    std::string success;
    std::string warning;
    std::string danger;
    std::string highlight;
};

class ThemeManager {
public:
    static ThemeManager& get_instance();
    
    void set_theme(const std::string& name);
    Theme get_current_theme() const;
    std::vector<std::string> get_available_themes() const;
    
private:
    ThemeManager();
    
    std::string current_theme_name_;
    std::unordered_map<std::string, Theme> themes_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_THEME_MANAGER_HPP

#ifndef NEXUS_OS_LAYOUT_MANAGER_HPP
#define NEXUS_OS_LAYOUT_MANAGER_HPP

#include <windows.h>
#include <string>
#include <unordered_map>

namespace nexus_os::ui {

struct Rect {
    int x;
    int y;
    int w;
    int h;
    RECT to_rect() const {
        return RECT{ x, y, x + w, y + h };
    }
};

class LayoutManager {
public:
    static LayoutManager& get_instance();
    
    void update_layout(int width, int height);
    Rect get_panel_rect(const std::string& name) const;
    void set_panel_rect(const std::string& name, Rect rect);
    
private:
    LayoutManager();
    std::unordered_map<std::string, Rect> layouts_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_LAYOUT_MANAGER_HPP

#include "nexus_os/ui/layout_manager.hpp"

namespace nexus_os::ui {

LayoutManager& LayoutManager::get_instance() {
    static LayoutManager instance;
    return instance;
}

LayoutManager::LayoutManager() {
    update_layout(960, 742);
}

void LayoutManager::update_layout(int width, int height) {
    // Menu bar takes top 22 pixels
    layouts_["menu_bar"] = {0, 0, width, 22};
    
    // Toolbar takes next 32 pixels
    layouts_["toolbar"] = {0, 22, width, 32};
    
    // Status Bar takes bottom 20 pixels
    layouts_["status_bar"] = {0, height - 20, width, 20};
    
    // Terminal occupies bottom 25% height (e.g. 160 pixels above status bar)
    int term_h = 160;
    layouts_["terminal"] = {0, height - 20 - term_h, width, term_h};
    
    // Terminal splitter line
    layouts_["splitter"] = {0, height - 20 - term_h - 5, width, 5};
    
    // Dashboard (Control Center) occupies remaining space
    int dash_y = 54; // 22 + 32
    int dash_h = height - 20 - term_h - 5 - dash_y; // 742 - 20 - 160 - 5 - 54 = 503
    layouts_["dashboard"] = {0, dash_y, width, dash_h};
    
    // Control center left column panels (width: 295)
    // CPU, memory, resource
    int gap = 10;
    int left_w = 295;
    layouts_["cpu"] = {gap, dash_y + gap, left_w, 130};
    layouts_["memory"] = {gap, dash_y + gap + 130 + gap, left_w, 180};
    
    // Resource takes remaining height of left column: 503 - 340 - 10 = 153
    int res_y = dash_y + gap + 130 + gap + 180 + gap; // dash_y + 340
    int res_h = dash_h - 340 - gap;
    layouts_["resource"] = {gap, res_y, left_w, res_h};
    
    // Control center right column panels (starts at x = 315, fills remaining width)
    int right_x = gap + left_w + gap; // 10 + 295 + 10 = 315
    int right_w = width - right_x - gap; // 960 - 315 - 10 = 635
    
    layouts_["process"] = {right_x, dash_y + gap, right_w, 150};
    
    int middle_y = dash_y + gap + 150 + gap; // dash_y + 170
    int q_w = (right_w - gap) / 2; // (635 - 10) / 2 = 312
    layouts_["queues"] = {right_x, middle_y, q_w, 110};
    layouts_["notification"] = {right_x + q_w + gap, middle_y, right_w - q_w - gap, 110};
    
    int act_y = middle_y + 110 + gap; // dash_y + 290
    layouts_["activity"] = {right_x, act_y, right_w, 80};
    
    int log_y = act_y + 80 + gap; // dash_y + 380
    int log_h = dash_h - 380 - gap;
    layouts_["logs"] = {right_x, log_y, right_w, log_h};
}

Rect LayoutManager::get_panel_rect(const std::string& name) const {
    auto it = layouts_.find(name);
    if (it != layouts_.end()) {
        return it->second;
    }
    return {0, 0, 0, 0};
}

void LayoutManager::set_panel_rect(const std::string& name, Rect rect) {
    layouts_[name] = rect;
}

} // namespace nexus_os::ui

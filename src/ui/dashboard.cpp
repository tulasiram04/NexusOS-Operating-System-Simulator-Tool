#include "nexus_os/ui/dashboard.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/shell/shell.hpp"
#include "nexus_os/core/kernel.hpp"
#include <chrono>

extern HWND g_hwnd;

namespace nexus_os::ui {

Dashboard& Dashboard::get_instance() {
    static Dashboard instance;
    return instance;
}

Dashboard::Dashboard() : run_thread_(false) {}

Dashboard::~Dashboard() {
    stop_refresh_thread();
}

void Dashboard::init() {
    // Initial setup of coordinates
    RECT rect;
    if (g_hwnd && GetClientRect(g_hwnd, &rect)) {
        LayoutManager::get_instance().update_layout(rect.right - rect.left, rect.bottom - rect.top);
    } else {
        LayoutManager::get_instance().update_layout(960, 742);
    }
}

void Dashboard::render_to_dc(HDC hdc, int w, int h) {
    std::lock_guard<std::mutex> lock(render_mutex_);
    
    // 1. Layout recalculations
    cpu_panel_.layout();
    memory_panel_.layout();
    process_panel_.layout();
    queue_panel_.layout();
    resource_panel_.layout();
    activity_panel_.layout();
    notification_panel_.layout();
    event_log_panel_.layout();
    
    // 2. State updates
    cpu_panel_.update();
    memory_panel_.update();
    process_panel_.update();
    queue_panel_.update();
    resource_panel_.update();
    activity_panel_.update();
    notification_panel_.update();
    event_log_panel_.update();
    
    // 3. Drawing children GDI components
    cpu_panel_.render(hdc);
    memory_panel_.render(hdc);
    process_panel_.render(hdc);
    queue_panel_.render(hdc);
    resource_panel_.render(hdc);
    activity_panel_.render(hdc);
    notification_panel_.render(hdc);
    event_log_panel_.render(hdc);
}

void Dashboard::start_refresh_thread() {
    if (run_thread_) return;
    run_thread_ = true;
    refresh_thread_ = std::thread(&Dashboard::refresh_loop, this);
}

void Dashboard::stop_refresh_thread() {
    if (!run_thread_) return;
    run_thread_ = false;
    if (refresh_thread_.joinable()) {
        refresh_thread_.join();
    }
}

void Dashboard::refresh_loop() {
    while (run_thread_) {
        // Trigger a Win32 window repaint message asynchronously (Luna desktop repaints)
        if (g_hwnd) {
            InvalidateRect(g_hwnd, NULL, FALSE);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
}

} // namespace nexus_os::ui

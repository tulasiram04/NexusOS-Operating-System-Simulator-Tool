#ifndef NEXUS_OS_DASHBOARD_HPP
#define NEXUS_OS_DASHBOARD_HPP

#include <windows.h>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>

// Core modular panel headers
#include "nexus_os/ui/cpu_panel.hpp"
#include "nexus_os/ui/memory_panel.hpp"
#include "nexus_os/ui/process_panel.hpp"
#include "nexus_os/ui/queue_panel.hpp"
#include "nexus_os/ui/resource_panel.hpp"
#include "nexus_os/ui/current_activity_panel.hpp"
#include "nexus_os/ui/notification_panel.hpp"
#include "nexus_os/ui/event_log_panel.hpp"

namespace nexus_os::ui {

class Dashboard {
public:
    static Dashboard& get_instance();
    
    void init();
    void render_to_dc(HDC hdc, int w, int h);
    
    void start_refresh_thread();
    void stop_refresh_thread();
    
private:
    Dashboard();
    ~Dashboard();
    
    void refresh_loop();
    
    std::thread refresh_thread_;
    std::atomic<bool> run_thread_;
    std::mutex render_mutex_;
    
    // Panel components
    CPUPanel cpu_panel_;
    MemoryPanel memory_panel_;
    ProcessPanel process_panel_;
    QueuePanel queue_panel_;
    ResourcePanel resource_panel_;
    CurrentActivityPanel activity_panel_;
    NotificationPanel notification_panel_;
    EventLogPanel event_log_panel_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_DASHBOARD_HPP

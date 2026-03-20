#ifndef NEXUS_OS_SYS_MONITOR_HPP
#define NEXUS_OS_SYS_MONITOR_HPP

#include <string>

namespace nexus_os::monitor {

class SystemMonitor {
public:
    SystemMonitor();
    
    // Enters a real-time terminal dashboard refreshing every second
    void run_live_monitor();
    
    // Returns the current status of all OS metrics formatted as a dashboard
    std::string get_dashboard_string() const;
};

} // namespace nexus_os::monitor

#endif // NEXUS_OS_SYS_MONITOR_HPP

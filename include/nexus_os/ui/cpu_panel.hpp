#ifndef NEXUS_OS_CPU_PANEL_HPP
#define NEXUS_OS_CPU_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <string>
#include <cstdint>

namespace nexus_os::ui {

class CPUPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    
    // Cached stats
    std::wstring running_proc_text_;
    int running_pid_ = 0;
    uint32_t current_tick_ = 0;
    uint32_t switch_count_ = 0;
    uint32_t total_burst_ = 0;
    uint32_t burst_left_ = 0;
    std::wstring sched_mode_;
    uint32_t used_mem_ = 0;
    uint32_t total_mem_ = 0;
    int mem_pct_ = 0;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_CPU_PANEL_HPP

#ifndef NEXUS_OS_PROCESS_PANEL_HPP
#define NEXUS_OS_PROCESS_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <string>
#include <cstdint>

namespace nexus_os::ui {

struct GdiProcessRow {
    int pid;
    std::wstring name;
    std::wstring state;
    int priority;
    int burst;
    int left;
    uint32_t memory;
    bool is_running;
    bool is_terminated;
    bool is_new;
};

class ProcessPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    std::vector<GdiProcessRow> rows_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_PROCESS_PANEL_HPP

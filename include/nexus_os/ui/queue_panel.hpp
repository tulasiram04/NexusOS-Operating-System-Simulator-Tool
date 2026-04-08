#ifndef NEXUS_OS_QUEUE_PANEL_HPP
#define NEXUS_OS_QUEUE_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <string>

namespace nexus_os::ui {

class QueuePanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    std::vector<std::wstring> ready_procs_;
    std::vector<std::wstring> waiting_procs_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_QUEUE_PANEL_HPP

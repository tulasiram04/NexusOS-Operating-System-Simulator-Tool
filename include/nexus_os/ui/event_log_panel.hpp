#ifndef NEXUS_OS_EVENT_LOG_PANEL_HPP
#define NEXUS_OS_EVENT_LOG_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <string>

namespace nexus_os::ui {

struct GdiLogLine {
    std::wstring module;
    std::wstring message;
    std::wstring time_str;
    int severity;
};

class EventLogPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    std::vector<GdiLogLine> logs_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_EVENT_LOG_PANEL_HPP

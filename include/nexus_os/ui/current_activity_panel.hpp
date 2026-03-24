#ifndef NEXUS_OS_CURRENT_ACTIVITY_PANEL_HPP
#define NEXUS_OS_CURRENT_ACTIVITY_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <string>

namespace nexus_os::ui {

class CurrentActivityPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_CURRENT_ACTIVITY_PANEL_HPP

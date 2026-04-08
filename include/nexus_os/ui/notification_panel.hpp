#ifndef NEXUS_OS_NOTIFICATION_PANEL_HPP
#define NEXUS_OS_NOTIFICATION_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <string>

namespace nexus_os::ui {

class NotificationPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_NOTIFICATION_PANEL_HPP

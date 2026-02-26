#ifndef NEXUS_OS_RESOURCE_PANEL_HPP
#define NEXUS_OS_RESOURCE_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <string>

namespace nexus_os::ui {

struct GdiResourceRow {
    std::wstring resource_name;
    std::wstring status;
    COLORREF status_color;
};

class ResourcePanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    std::vector<GdiResourceRow> rows_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_RESOURCE_PANEL_HPP

#ifndef NEXUS_OS_IPANEL_HPP
#define NEXUS_OS_IPANEL_HPP

#include <windows.h>

namespace nexus_os::ui {

class IPanel {
public:
    virtual ~IPanel() = default;
    virtual void layout() = 0;
    virtual void update() = 0;
    virtual void render(HDC hdc) = 0;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_IPANEL_HPP

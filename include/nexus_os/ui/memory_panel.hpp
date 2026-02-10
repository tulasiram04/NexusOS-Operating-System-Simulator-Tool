#ifndef NEXUS_OS_MEMORY_PANEL_HPP
#define NEXUS_OS_MEMORY_PANEL_HPP

#include "nexus_os/ui/ipanel.hpp"
#include <vector>
#include <cstdint>

namespace nexus_os::ui {

class MemoryPanel : public IPanel {
public:
    void layout() override;
    void update() override;
    void render(HDC hdc) override;
    
private:
    RECT rc_ = {0,0,0,0};
    
    // Defragmenter map cells
    std::vector<std::pair<int, COLORREF>> cells_;
    uint32_t total_mem_ = 0;
    uint32_t free_mem_ = 0;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_MEMORY_PANEL_HPP

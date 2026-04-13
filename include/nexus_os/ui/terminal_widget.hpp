#ifndef NEXUS_OS_TERMINAL_WIDGET_HPP
#define NEXUS_OS_TERMINAL_WIDGET_HPP

#include <windows.h>
#include <string>
#include <vector>

namespace nexus_os::ui {

class TerminalWidget {
public:
    void layout();
    void render(HDC hdc, const std::vector<std::string>& console_lines, const std::string& current_input, int cursor_pos);
    
private:
    RECT rc_ = {0,0,0,0};
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_TERMINAL_WIDGET_HPP

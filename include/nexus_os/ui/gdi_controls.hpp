#ifndef NEXUS_OS_GDI_CONTROLS_HPP
#define NEXUS_OS_GDI_CONTROLS_HPP

#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/kernel.hpp"
#include <windows.h>
#include <string>
#include <vector>

namespace nexus_os::ui {

class MenuBar {
public:
    void render(HDC hdc, RECT rc) {
        GDIRenderer::draw_menu_bar(hdc, rc, { L"File", L"Edit", L"View", L"Simulation", L"Tools", L"Help" });
    }
};

class ToolBar {
public:
    void render(HDC hdc, RECT rc) {
        GDIRenderer::draw_toolbar_background(hdc, rc);
        GDIRenderer::draw_xp_button(hdc, RECT{ rc.left + 10, rc.top + 3, rc.left + 60, rc.bottom - 3 }, L"▶ Run", false);
        GDIRenderer::draw_xp_button(hdc, RECT{ rc.left + 65, rc.top + 3, rc.left + 115, rc.bottom - 3 }, L"⬛ Stop", false);
        GDIRenderer::draw_xp_button(hdc, RECT{ rc.left + 120, rc.top + 3, rc.left + 175, rc.bottom - 3 }, L"🗑 Clear", false);
        GDIRenderer::draw_xp_button(hdc, RECT{ rc.left + 180, rc.top + 3, rc.left + 230, rc.bottom - 3 }, L"❓ Help", false);
    }
};

class StatusBar {
public:
    void render(HDC hdc, RECT rc) {
        auto& k = core::Kernel::get_instance();
        std::string username = k.get_security_module().get_current_user().username;
        std::wstring wuser = std::wstring(username.begin(), username.end());
        
        uint32_t tick = k.get_current_tick();
        uint32_t uptime_sec = tick / 10;
        uint32_t hh = uptime_sec / 3600;
        uint32_t mm = (uptime_sec % 3600) / 60;
        uint32_t ss = uptime_sec % 60;
        wchar_t uptime_buf[32];
        swprintf_s(uptime_buf, L"Uptime: %02d:%02d:%02d", hh, mm, ss);
        
        GDIRenderer::draw_status_bar(hdc, rc, { L"System Status: READY", uptime_buf, L"User: " + wuser }, { 200, 150, 150 });
    }
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_GDI_CONTROLS_HPP

#include "nexus_os/ui/notification_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/shell/shell.hpp"
#include <chrono>

namespace nexus_os::ui {

void NotificationPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("notification").to_rect();
}

void NotificationPanel::update() {}

void NotificationPanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Live Alerts / System Notifications", rc_);
    
    RECT listRc = { rc_.left + 10, rc_.top + 25, rc_.right - 10, rc_.bottom - 10 };
    HBRUSH hWhite = CreateSolidBrush(RGB(22, 27, 34)); // Dark canvas background
    FillRect(hdc, &listRc, hWhite);
    DeleteObject(hWhite);
    
    // Draw 1px border
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPenBorder = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrushBorder = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, listRc.left, listRc.top, listRc.right, listRc.bottom);
    SelectObject(hdc, oldBrushBorder);
    SelectObject(hdc, oldPenBorder);
    DeleteObject(hBorderPen);
    
    auto* shell = shell::Shell::get_instance();
    if (!shell) return;
    
    auto notifications = shell->get_notifications();
    auto now = std::chrono::steady_clock::now();
    
    int start_y = listRc.top + 5;
    int item_h = 16;
    int drawn_count = 0;
    
    for (auto it = notifications.rbegin(); it != notifications.rend(); ++it) {
        if (start_y + item_h >= listRc.bottom - 2) break;
        
        auto age_sec = std::chrono::duration_cast<std::chrono::milliseconds>(now - it->timestamp).count() / 1000.0;
        if (age_sec < 3.0) {
            std::string msg = it->message;
            std::wstring wmsg = std::wstring(msg.begin(), msg.end());
            
            // Draw alert icon
            HICON hAlertIcon = LoadIcon(NULL, IDI_INFORMATION);
            if (hAlertIcon) {
                DrawIconEx(hdc, listRc.left + 5, start_y, hAlertIcon, 12, 12, 0, NULL, DI_NORMAL);
            }
            
            SetTextColor(hdc, RGB(57, 219, 100)); // Modern neon green alert message
            SetBkMode(hdc, TRANSPARENT);
            TextOutW(hdc, listRc.left + 22, start_y - 2, wmsg.c_str(), static_cast<int>(wmsg.length()));
            
            start_y += item_h;
            drawn_count++;
        }
    }
    
    if (drawn_count == 0) {
        // Default System status message
        HICON hOkIcon = LoadIcon(NULL, IDI_APPLICATION);
        if (hOkIcon) {
            DrawIconEx(hdc, listRc.left + 8, listRc.top + 8, hOkIcon, 16, 16, 0, NULL, DI_NORMAL);
        }
        
        SetTextColor(hdc, RGB(57, 219, 100)); // Modern success neon green
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, listRc.left + 30, listRc.top + 8, L"System Status: ONLINE", 21);
        
        SetTextColor(hdc, RGB(110, 118, 129)); // Modern dim gray
        TextOutW(hdc, listRc.left + 30, listRc.top + 24, L"All kernel operations healthy.", 30);
    }
}

} // namespace nexus_os::ui

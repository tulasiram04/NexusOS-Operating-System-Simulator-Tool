#include "nexus_os/ui/event_log_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/logger.hpp"
#include <ctime>
#include <iomanip>
#include <sstream>

namespace nexus_os::ui {

void EventLogPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("logs").to_rect();
}

void EventLogPanel::update() {
    int max_logs = (rc_.bottom - rc_.top - 30) / 14;
    if (max_logs < 1) max_logs = 1;
    if (max_logs > 10) max_logs = 10;
    
    auto logs = core::Logger::get_instance().get_recent_logs(max_logs);
    
    logs_.clear();
    for (const auto& log : logs) {
        GdiLogLine gl;
        gl.module = std::wstring(log.module.begin(), log.module.end());
        gl.message = std::wstring(log.message.begin(), log.message.end());
        gl.severity = static_cast<int>(log.severity);
        
        char time_buf[30];
        std::time_t temp = static_cast<std::time_t>(log.timestamp);
#ifdef _MSC_VER
        struct tm time_info;
        localtime_s(&time_info, &temp);
        std::strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time_info);
#else
        std::tm* time_info = std::localtime(&temp);
        if (time_info) {
            std::strftime(time_buf, sizeof(time_buf), "%H:%M:%S", time_info);
        } else {
            snprintf(time_buf, sizeof(time_buf), "%lld", (long long)temp);
        }
#endif
        std::string ts(time_buf);
        gl.time_str = std::wstring(ts.begin(), ts.end());
        
        logs_.push_back(gl);
    }
}

void EventLogPanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Live System Event Logs", rc_);
    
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
    
    // Set Courier New font for log monospace text
    HFONT hLogFont = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Courier New");
    HFONT hLogBoldFont = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Courier New");
    
    int start_y = listRc.top + 3;
    int line_h = 13;
    
    for (size_t i = 0; i < logs_.size(); ++i) {
        if (start_y + line_h >= listRc.bottom - 2) break;
        
        bool is_newest = (i == logs_.size() - 1);
        HFONT oldFont = (HFONT)SelectObject(hdc, is_newest ? hLogBoldFont : hLogFont);
        
        COLORREF color = RGB(201, 209, 217); // Modern off-white
        if (logs_[i].severity == static_cast<int>(core::LogSeverity::WARNING)) {
            color = RGB(241, 224, 90); // Warm amber
        } else if (logs_[i].severity == static_cast<int>(core::LogSeverity::ERR) ||
                   logs_[i].severity == static_cast<int>(core::LogSeverity::CRITICAL)) {
            color = RGB(255, 123, 114); // Soft red
        }
        
        if (is_newest) {
            color = RGB(56, 139, 253); // Accent blue/cyan for the newest log line!
        }
        
        std::wstring line_text = L"[" + logs_[i].time_str + L"] [" + logs_[i].module + L"] " + logs_[i].message;
        if (is_newest) {
            line_text = L"► " + line_text;
        } else {
            line_text = L"  " + line_text;
        }
        
        SetTextColor(hdc, color);
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, listRc.left + 5, start_y, line_text.c_str(), static_cast<int>(line_text.length()));
        
        SelectObject(hdc, oldFont);
        start_y += line_h;
    }
    
    DeleteObject(hLogFont);
    DeleteObject(hLogBoldFont);
}

} // namespace nexus_os::ui

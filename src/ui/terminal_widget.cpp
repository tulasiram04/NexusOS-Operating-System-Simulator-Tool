#include "nexus_os/ui/terminal_widget.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/shell/shell.hpp"
#include "nexus_os/core/kernel.hpp"

namespace nexus_os::ui {

static std::wstring clean_ansi_to_wstring(const std::string& str) {
    std::string clean = "";
    bool inside = false;
    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '\033') {
            inside = true;
        } else if (inside && str[i] == 'm') {
            inside = false;
        } else if (!inside) {
            clean += str[i];
        }
    }
    if (clean.empty()) return L"";
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &clean[0], (int)clean.size(), NULL, 0);
    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &clean[0], (int)clean.size(), &wstr[0], size_needed);
    return wstr;
}

void TerminalWidget::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("terminal").to_rect();
}

void TerminalWidget::render(HDC hdc, const std::vector<std::string>& console_lines, const std::string& current_input, int cursor_pos) {
    // 1. Draw solid dark container background
    HBRUSH hBlack = CreateSolidBrush(RGB(13, 17, 23)); // Modern deep slate terminal
    FillRect(hdc, &rc_, hBlack);
    DeleteObject(hBlack);
    
    // Flat border
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc_.left, rc_.top, rc_.right, rc_.bottom);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(hBorderPen);
    
    // Load Consolas monospace font
    int font_h = 14;
    HFONT hFont = CreateFontW(font_h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    
    SetTextColor(hdc, RGB(201, 209, 217)); // Modern light gray terminal logs
    SetBkMode(hdc, TRANSPARENT);
    
    int line_h = 14;
    int pad_x = rc_.left + 8;
    int pad_y = rc_.top + 6;
    
    // We reserve the very last row for the prompt input line
    int max_logs = (rc_.bottom - rc_.top - 16) / line_h - 1;
    if (max_logs < 1) max_logs = 1;
    
    auto* shell = shell::Shell::get_instance();
    int scroll_offset = shell ? shell->get_scroll_offset() : 0;
    
    int total_lines = static_cast<int>(console_lines.size());
    int start_idx = total_lines - max_logs - scroll_offset;
    if (start_idx < 0) start_idx = 0;
    
    int draw_y = pad_y;
    for (int i = 0; i < max_logs; ++i) {
        int idx = start_idx + i;
        if (idx >= total_lines) break;
        
        std::wstring line_w = clean_ansi_to_wstring(console_lines[idx]);
        TextOutW(hdc, pad_x, draw_y, line_w.c_str(), static_cast<int>(line_w.length()));
        draw_y += line_h;
    }
    
    // Draw active prompt input line at the bottom
    int prompt_y = rc_.bottom - 20;
    auto& k = core::Kernel::get_instance();
    std::string username = k.get_security_module().get_current_user().username;
    std::string dir = shell ? shell->get_current_dir() : "/";
    
    std::wstring user_w = std::wstring(username.begin(), username.end()) + L"@nexusos";
    std::wstring colon = L":";
    std::wstring dir_w = std::wstring(dir.begin(), dir.end());
    std::wstring dollar = L"$ ";
    
    // Draw username in Accent Blue
    SetTextColor(hdc, RGB(88, 166, 255));
    TextOutW(hdc, pad_x, prompt_y, user_w.c_str(), static_cast<int>(user_w.length()));
    SIZE user_sz;
    GetTextExtentPoint32W(hdc, user_w.c_str(), static_cast<int>(user_w.length()), &user_sz);
    
    // Draw colon in light gray
    SetTextColor(hdc, RGB(201, 209, 217));
    TextOutW(hdc, pad_x + user_sz.cx, prompt_y, colon.c_str(), 1);
    SIZE colon_sz;
    GetTextExtentPoint32W(hdc, colon.c_str(), 1, &colon_sz);
    
    // Draw folder path in Modern Green
    SetTextColor(hdc, RGB(57, 219, 100));
    TextOutW(hdc, pad_x + user_sz.cx + colon_sz.cx, prompt_y, dir_w.c_str(), static_cast<int>(dir_w.length()));
    SIZE dir_sz;
    GetTextExtentPoint32W(hdc, dir_w.c_str(), static_cast<int>(dir_w.length()), &dir_sz);
    
    // Draw dollar in light gray
    SetTextColor(hdc, RGB(201, 209, 217));
    TextOutW(hdc, pad_x + user_sz.cx + colon_sz.cx + dir_sz.cx, prompt_y, dollar.c_str(), 2);
    SIZE dollar_sz;
    GetTextExtentPoint32W(hdc, dollar.c_str(), 2, &dollar_sz);
    
    int prompt_width = user_sz.cx + colon_sz.cx + dir_sz.cx + dollar_sz.cx;
    
    // Draw input text right after the prompt in pure white
    SetTextColor(hdc, RGB(255, 255, 255));
    std::wstring winput = std::wstring(current_input.begin(), current_input.end());
    TextOutW(hdc, pad_x + prompt_width, prompt_y, winput.c_str(), static_cast<int>(winput.length()));
    
    // Draw blinking cursor block at the cursor_pos offset
    std::wstring input_left = winput.substr(0, cursor_pos);
    SIZE cursor_offset_sz;
    GetTextExtentPoint32W(hdc, input_left.c_str(), static_cast<int>(input_left.length()), &cursor_offset_sz);
    
    if ((GetTickCount() / 500) % 2 == 0) {
        int cursor_x = pad_x + prompt_width + cursor_offset_sz.cx;
        RECT cursorRc = { cursor_x, prompt_y + 1, cursor_x + 8, prompt_y + 13 };
        HBRUSH hGreen = CreateSolidBrush(RGB(57, 219, 100)); // Neon green cursor
        FillRect(hdc, &cursorRc, hGreen);
        DeleteObject(hGreen);
    }
    
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
}

} // namespace nexus_os::ui

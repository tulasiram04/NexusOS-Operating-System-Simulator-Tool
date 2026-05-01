#include "nexus_os/ui/gdi_renderer.hpp"
#include <stdexcept>

namespace nexus_os::ui {

static HFONT get_tahoma_font() {
    static HFONT hFont = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    return hFont;
}

static HFONT get_tahoma_bold_font() {
    static HFONT hFont = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    return hFont;
}

static HFONT get_segoe_header_font() {
    static HFONT hFont = CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    return hFont;
}

void GDIRenderer::draw_group_box(HDC hdc, const std::wstring& title, RECT rc) {
    // 1. Draw solid dark panel background
    HBRUSH hPanelBg = CreateSolidBrush(RGB(28, 33, 40));
    FillRect(hdc, &rc, hPanelBg);
    DeleteObject(hPanelBg);

    // 2. Draw 1px flat border around panel
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(hBorderPen);

    // 3. Draw a modern header strip and title text at the top
    if (!title.empty()) {
        RECT headerRc = { rc.left + 1, rc.top + 1, rc.right - 1, rc.top + 20 };
        HBRUSH hHeaderBg = CreateSolidBrush(RGB(33, 38, 45));
        FillRect(hdc, &headerRc, hHeaderBg);
        DeleteObject(hHeaderBg);
        
        // Draw bottom divider line for header
        HPEN hDivPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
        HPEN oldP = (HPEN)SelectObject(hdc, hDivPen);
        MoveToEx(hdc, rc.left, rc.top + 20, NULL);
        LineTo(hdc, rc.right, rc.top + 20);
        SelectObject(hdc, oldP);
        DeleteObject(hDivPen);

        HFONT oldFont = (HFONT)SelectObject(hdc, get_segoe_header_font());
        SetTextColor(hdc, RGB(201, 209, 217)); // Modern light gray title
        SetBkMode(hdc, TRANSPARENT);
        
        RECT textRc = { rc.left + 10, rc.top + 2, rc.right - 10, rc.top + 18 };
        DrawTextW(hdc, title.c_str(), static_cast<int>(title.length()), &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
    }
}

void GDIRenderer::draw_table_header(HDC hdc, RECT rc, const std::vector<std::wstring>& headers, const std::vector<int>& widths) {
    HFONT oldFont = (HFONT)SelectObject(hdc, get_tahoma_bold_font());
    SetTextColor(hdc, RGB(139, 148, 158)); // Subtle text
    SetBkMode(hdc, TRANSPARENT);
    
    HBRUSH hBg = CreateSolidBrush(RGB(33, 38, 45));
    FillRect(hdc, &rc, hBg);
    DeleteObject(hBg);
    
    int current_x = rc.left;
    HPEN hGridPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hGridPen);
    
    for (size_t i = 0; i < headers.size(); ++i) {
        int w = (i < widths.size()) ? widths[i] : 80;
        RECT headerColRc = { current_x, rc.top, current_x + w, rc.bottom };
        
        // Draw bottom divider and right column divider
        MoveToEx(hdc, headerColRc.right - 1, headerColRc.top, NULL);
        LineTo(hdc, headerColRc.right - 1, headerColRc.bottom);
        
        RECT textRc = { headerColRc.left + 8, headerColRc.top + 2, headerColRc.right - 8, headerColRc.bottom - 2 };
        DrawTextW(hdc, headers[i].c_str(), static_cast<int>(headers[i].length()), &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        
        current_x += w;
    }
    
    // Bottom line
    MoveToEx(hdc, rc.left, rc.bottom - 1, NULL);
    LineTo(hdc, rc.right, rc.bottom - 1);
    
    SelectObject(hdc, oldPen);
    DeleteObject(hGridPen);
    SelectObject(hdc, oldFont);
}

void GDIRenderer::draw_progress_bar(HDC hdc, RECT rc, double percent, COLORREF bar_color) {
    // 1px border around progress bar
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HBRUSH hBgBrush = CreateSolidBrush(RGB(22, 27, 34)); // Dark input bg
    
    HPEN oldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBgBrush);
    
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(hBgBrush);
    DeleteObject(hBorderPen);
    
    RECT innerRc = { rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1 };
    int total_width = innerRc.right - innerRc.left;
    int progress_width = static_cast<int>((percent * total_width) / 100.0);
    
    if (progress_width > 0) {
        RECT fillRc = { innerRc.left, innerRc.top, innerRc.left + progress_width, innerRc.bottom };
        HBRUSH hBarBrush = CreateSolidBrush(bar_color);
        FillRect(hdc, &fillRc, hBarBrush);
        DeleteObject(hBarBrush);
    }
}

void GDIRenderer::draw_defrag_map(HDC hdc, RECT rc, const std::vector<std::pair<int, COLORREF>>& cells, int cols) {
    // Draw outer flat border
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HBRUSH hBg = CreateSolidBrush(RGB(22, 27, 34)); // Dark list background
    HPEN oldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBg);
    
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(hBg);
    DeleteObject(hBorderPen);
    
    RECT innerRc = { rc.left + 2, rc.top + 2, rc.right - 2, rc.bottom - 2 };
    
    if (cells.empty()) return;
    
    int inner_w = innerRc.right - innerRc.left;
    int inner_h = innerRc.bottom - innerRc.top;
    
    int rows = (static_cast<int>(cells.size()) + cols - 1) / cols;
    int cell_w = inner_w / cols;
    int cell_h = inner_h / rows;
    
    if (cell_w <= 0) cell_w = 1;
    if (cell_h <= 0) cell_h = 1;
    
    // Draw cells with a 1px border or spacing
    for (size_t i = 0; i < cells.size(); ++i) {
        int r = static_cast<int>(i) / cols;
        int c = static_cast<int>(i) % cols;
        
        // Subtract 1px to leave gaps between clusters (like modern defrag maps)
        RECT cellRc = {
            innerRc.left + c * cell_w + 1,
            innerRc.top + r * cell_h + 1,
            innerRc.left + (c + 1) * cell_w - 1,
            innerRc.top + (r + 1) * cell_h - 1
        };
        
        // If color is white (free), draw it as dark-gray in dark theme
        COLORREF color = cells[i].second;
        if (color == RGB(255, 255, 255)) {
            color = RGB(33, 38, 45); // Sleek empty slot color
        }
        
        HBRUSH hCellBrush = CreateSolidBrush(color);
        FillRect(hdc, &cellRc, hCellBrush);
        DeleteObject(hCellBrush);
    }
}

void GDIRenderer::draw_xp_button(HDC hdc, RECT rc, const std::wstring& text, bool pressed) {
    // Draw modern dark button
    HBRUSH hBg = CreateSolidBrush(pressed ? RGB(56, 139, 253) : RGB(33, 38, 45));
    FillRect(hdc, &rc, hBg);
    DeleteObject(hBg);
    
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, pressed ? RGB(56, 139, 253) : RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(hBorderPen);
    
    HFONT oldFont = (HFONT)SelectObject(hdc, get_tahoma_bold_font());
    SetTextColor(hdc, pressed ? RGB(255, 255, 255) : RGB(201, 209, 217));
    SetBkMode(hdc, TRANSPARENT);
    
    RECT textRc = rc;
    DrawTextW(hdc, text.c_str(), static_cast<int>(text.length()), &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    
    SelectObject(hdc, oldFont);
}

void GDIRenderer::draw_status_bar(HDC hdc, RECT rc, const std::vector<std::wstring>& panes, const std::vector<int>& widths) {
    // Draw top separator border line
    HPEN hTopPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hTopPen);
    MoveToEx(hdc, rc.left, rc.top, NULL);
    LineTo(hdc, rc.right, rc.top);
    SelectObject(hdc, oldPen);
    DeleteObject(hTopPen);
    
    // Draw status bar background
    RECT bgRc = { rc.left, rc.top + 1, rc.right, rc.bottom };
    HBRUSH hBg = CreateSolidBrush(RGB(16, 20, 24));
    FillRect(hdc, &bgRc, hBg);
    DeleteObject(hBg);
    
    HFONT oldFont = (HFONT)SelectObject(hdc, get_tahoma_font());
    SetTextColor(hdc, RGB(139, 148, 158));
    SetBkMode(hdc, TRANSPARENT);
    
    int current_x = rc.left + 8;
    HPEN hPanePen = CreatePen(PS_SOLID, 1, RGB(33, 38, 45));
    HPEN oldPen2 = (HPEN)SelectObject(hdc, hPanePen);
    
    for (size_t i = 0; i < panes.size(); ++i) {
        int w = (i < widths.size()) ? widths[i] : 100;
        RECT paneRc = { current_x, rc.top + 2, current_x + w, rc.bottom - 1 };
        
        // Draw pane separating vertical line on the right
        MoveToEx(hdc, paneRc.right, rc.top + 4, NULL);
        LineTo(hdc, paneRc.right, rc.bottom - 4);
        
        RECT textRc = { paneRc.left + 5, paneRc.top, paneRc.right - 5, paneRc.bottom };
        DrawTextW(hdc, panes[i].c_str(), static_cast<int>(panes[i].length()), &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        
        current_x += (w + 10);
    }
    
    SelectObject(hdc, oldPen2);
    DeleteObject(hPanePen);
    SelectObject(hdc, oldFont);
}

void GDIRenderer::draw_menu_bar(HDC hdc, RECT rc, const std::vector<std::wstring>& items) {
    HBRUSH hBg = CreateSolidBrush(RGB(16, 20, 24));
    FillRect(hdc, &rc, hBg);
    DeleteObject(hBg);
    
    // Bottom border dividing line
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
    MoveToEx(hdc, rc.left, rc.bottom - 1, NULL);
    LineTo(hdc, rc.right, rc.bottom - 1);
    SelectObject(hdc, oldPen);
    DeleteObject(hPen);
    
    HFONT oldFont = (HFONT)SelectObject(hdc, get_tahoma_font());
    SetTextColor(hdc, RGB(201, 209, 217));
    SetBkMode(hdc, TRANSPARENT);
    
    int current_x = rc.left + 15;
    for (const auto& item : items) {
        SIZE sz;
        GetTextExtentPoint32W(hdc, item.c_str(), static_cast<int>(item.length()), &sz);
        TextOutW(hdc, current_x, rc.top + (rc.bottom - rc.top - sz.cy) / 2, item.c_str(), static_cast<int>(item.length()));
        current_x += (sz.cx + 24);
    }
    SelectObject(hdc, oldFont);
}

void GDIRenderer::draw_toolbar_background(HDC hdc, RECT rc) {
    HBRUSH hBg = CreateSolidBrush(RGB(16, 20, 24));
    FillRect(hdc, &rc, hBg);
    DeleteObject(hBg);
    
    // Draw 1px bottom dividing border
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
    MoveToEx(hdc, rc.left, rc.bottom - 1, NULL);
    LineTo(hdc, rc.right, rc.bottom - 1);
    SelectObject(hdc, oldPen);
    DeleteObject(hPen);
}

void GDIRenderer::draw_list_item(HDC hdc, RECT rc, const std::wstring& text, bool selected, COLORREF text_color) {
    HFONT oldFont = (HFONT)SelectObject(hdc, get_tahoma_font());
    
    if (selected) {
        HBRUSH hSelBrush = CreateSolidBrush(RGB(56, 139, 253)); // Selection blue/slate
        FillRect(hdc, &rc, hSelBrush);
        DeleteObject(hSelBrush);
        SetTextColor(hdc, RGB(255, 255, 255));
    } else {
        SetTextColor(hdc, text_color);
    }
    
    SetBkMode(hdc, TRANSPARENT);
    RECT textRc = { rc.left + 6, rc.top + 2, rc.right - 6, rc.bottom - 2 };
    DrawTextW(hdc, text.c_str(), static_cast<int>(text.length()), &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    
    SelectObject(hdc, oldFont);
}

} // namespace nexus_os::ui

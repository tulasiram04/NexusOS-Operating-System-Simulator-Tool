#ifndef NEXUS_OS_GDI_RENDERER_HPP
#define NEXUS_OS_GDI_RENDERER_HPP

#include <windows.h>
#include <string>
#include <vector>

namespace nexus_os::ui {

class GDIRenderer {
public:
    static void draw_group_box(HDC hdc, const std::wstring& title, RECT rc);
    static void draw_table_header(HDC hdc, RECT rc, const std::vector<std::wstring>& headers, const std::vector<int>& widths);
    static void draw_progress_bar(HDC hdc, RECT rc, double percent, COLORREF bar_color);
    static void draw_defrag_map(HDC hdc, RECT rc, const std::vector<std::pair<int, COLORREF>>& cells, int cols);
    static void draw_xp_button(HDC hdc, RECT rc, const std::wstring& text, bool pressed);
    static void draw_status_bar(HDC hdc, RECT rc, const std::vector<std::wstring>& panes, const std::vector<int>& widths);
    static void draw_menu_bar(HDC hdc, RECT rc, const std::vector<std::wstring>& items);
    static void draw_toolbar_background(HDC hdc, RECT rc);
    static void draw_list_item(HDC hdc, RECT rc, const std::wstring& text, bool selected, COLORREF text_color);
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_GDI_RENDERER_HPP

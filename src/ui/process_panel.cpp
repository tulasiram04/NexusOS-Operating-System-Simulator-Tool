#include "nexus_os/ui/process_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/kernel.hpp"
#include <sstream>
#include <iomanip>

namespace nexus_os::ui {

void ProcessPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("process").to_rect();
}

void ProcessPanel::update() {
    auto& k = core::Kernel::get_instance();
    uint32_t current_tick = k.get_current_tick();
    auto processes = k.get_process_manager().get_all_processes();
    
    rows_.clear();
    for (const auto& p : processes) {
        if (p->state == core::ProcessState::TERMINATED) {
            if (current_tick - p->completion_time > 12) {
                continue;
            }
        }
        
        GdiProcessRow row;
        row.pid = p->pid;
        row.name = std::wstring(p->name.begin(), p->name.end());
        
        std::string state_str = core::to_string(p->state);
        row.state = std::wstring(state_str.begin(), state_str.end());
        
        row.priority = p->priority;
        row.burst = p->total_burst_time;
        row.left = p->burst_time;
        row.memory = p->memory_size;
        
        row.is_running = (p->state == core::ProcessState::RUNNING);
        row.is_terminated = (p->state == core::ProcessState::TERMINATED);
        row.is_new = (current_tick - p->arrival_time <= 12);
        
        rows_.push_back(row);
    }
}

void ProcessPanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Task List / Process Table", rc_);
    
    // Draw columns headers
    RECT headerRc = { rc_.left + 10, rc_.top + 25, rc_.right - 10, rc_.top + 45 };
    std::vector<std::wstring> headers = { L"PID", L"Image Name", L"State", L"Pri", L"Burst T.", L"Left", L"Memory" };
    std::vector<int> widths = { 50, 100, 100, 40, 60, 60, 80 };
    
    GDIRenderer::draw_table_header(hdc, headerRc, headers, widths);
    
    // Draw table background grid (dark background)
    RECT gridRc = { rc_.left + 10, rc_.top + 45, rc_.right - 10, rc_.bottom - 10 };
    HBRUSH hBg = CreateSolidBrush(RGB(22, 27, 34));
    FillRect(hdc, &gridRc, hBg);
    DeleteObject(hBg);
    
    // Draw list border
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPenBorder = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrushBorder = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, gridRc.left, gridRc.top, gridRc.right, gridRc.bottom);
    SelectObject(hdc, oldBrushBorder);
    SelectObject(hdc, oldPenBorder);
    DeleteObject(hBorderPen);
    
    int row_y = rc_.top + 47;
    int row_h = 16;
    
    for (size_t i = 0; i < rows_.size(); ++i) {
        if (row_y + row_h >= rc_.bottom - 12) break;
        
        RECT itemRc = { gridRc.left + 2, row_y, gridRc.right - 2, row_y + row_h };
        
        COLORREF text_color = RGB(201, 209, 217); // Modern off-white
        if (rows_[i].is_terminated) {
            text_color = RGB(110, 118, 129); // Modern dim gray
        } else if (rows_[i].is_new) {
            text_color = RGB(88, 166, 255); // Accent blue
        }
        
        // Select row background if running
        if (rows_[i].is_running) {
            HBRUSH hSel = CreateSolidBrush(RGB(56, 139, 253)); // Accent blue highlight
            FillRect(hdc, &itemRc, hSel);
            DeleteObject(hSel);
            text_color = RGB(255, 255, 255);
        }
        
        // Print column cells
        int cur_x = itemRc.left + 5;
        auto draw_cell_text = [&](int idx, const std::wstring& val, int w) {
            SetTextColor(hdc, text_color);
            SetBkMode(hdc, TRANSPARENT);
            TextOutW(hdc, cur_x, itemRc.top + 2, val.c_str(), static_cast<int>(val.length()));
            cur_x += w;
        };
        
        draw_cell_text(0, std::to_wstring(rows_[i].pid), 50);
        draw_cell_text(1, rows_[i].name, 100);
        draw_cell_text(2, rows_[i].state, 100);
        draw_cell_text(3, std::to_wstring(rows_[i].priority), 40);
        draw_cell_text(4, std::to_wstring(rows_[i].burst), 60);
        draw_cell_text(5, std::to_wstring(rows_[i].left), 60);
        draw_cell_text(6, std::to_wstring(rows_[i].memory) + L" KB", 80);
        
        // Draw grid divider line below row
        HPEN hGridPen = CreatePen(PS_SOLID, 1, RGB(33, 38, 45)); // Slate separator
        HPEN oldPen = (HPEN)SelectObject(hdc, hGridPen);
        MoveToEx(hdc, gridRc.left + 1, row_y + row_h, NULL);
        LineTo(hdc, gridRc.right - 1, row_y + row_h);
        SelectObject(hdc, oldPen);
        DeleteObject(hGridPen);
        
        row_y += row_h;
    }
}

} // namespace nexus_os::ui

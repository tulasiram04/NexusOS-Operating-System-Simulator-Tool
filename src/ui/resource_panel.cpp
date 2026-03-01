#include "nexus_os/ui/resource_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/kernel.hpp"

namespace nexus_os::ui {

void ResourcePanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("resource").to_rect();
}

void ResourcePanel::update() {
    auto& k = core::Kernel::get_instance();
    auto& rm = k.get_resource_manager();
    
    auto totals = rm.get_total_resources();
    auto avail = rm.get_available_resources();
    auto alloc = rm.get_allocation_matrix();
    
    rows_.clear();
    for (const auto& [name, total_val] : totals) {
        GdiResourceRow row;
        row.resource_name = std::wstring(name.begin(), name.end());
        
        uint32_t av_val = 0;
        auto av_it = avail.find(name);
        if (av_it != avail.end()) {
            av_val = av_it->second;
        }
        
        std::wstring holders = L"";
        for (const auto& [pid, res_map] : alloc) {
            auto it = res_map.find(name);
            if (it != res_map.end() && it->second > 0) {
                if (!holders.empty()) holders += L", ";
                holders += L"PID " + std::to_wstring(pid) + L" (" + std::to_wstring(it->second) + L")";
            }
        }
        
        if (holders.empty()) {
            row.status = L"Free (Available: " + std::to_wstring(av_val) + L" / " + std::to_wstring(total_val) + L")";
            row.status_color = RGB(57, 219, 100); // Neon Green
        } else {
            row.status = L"Allocated to " + holders;
            row.status_color = RGB(255, 123, 114); // Neon Red
        }
        
        rows_.push_back(row);
    }
}

void ResourcePanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Physical hardware Resource Allocation Matrix", rc_);
    
    RECT headerRc = { rc_.left + 10, rc_.top + 25, rc_.right - 10, rc_.top + 45 };
    std::vector<std::wstring> headers = { L"Resource", L"Allocation Status" };
    std::vector<int> widths = { 80, rc_.right - rc_.left - 100 };
    GDIRenderer::draw_table_header(hdc, headerRc, headers, widths);
    
    RECT listRc = { rc_.left + 10, rc_.top + 45, rc_.right - 10, rc_.bottom - 10 };
    HBRUSH hWhite = CreateSolidBrush(RGB(22, 27, 34)); // Dark list canvas background
    FillRect(hdc, &listRc, hWhite);
    DeleteObject(hWhite);
    
    // Draw 1px border around list canvas
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPenBorder = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrushBorder = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, listRc.left, listRc.top, listRc.right, listRc.bottom);
    SelectObject(hdc, oldBrushBorder);
    SelectObject(hdc, oldPenBorder);
    DeleteObject(hBorderPen);
    
    int row_y = rc_.top + 47;
    int row_h = 16;
    
    for (size_t i = 0; i < rows_.size(); ++i) {
        if (row_y + row_h >= rc_.bottom - 12) break;
        
        RECT rowRc = { listRc.left + 2, row_y, listRc.right - 2, row_y + row_h };
        
        // Print Resource Name
        SetTextColor(hdc, RGB(201, 209, 217)); // Modern light gray
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, rowRc.left + 5, rowRc.top + 2, rows_[i].resource_name.c_str(), static_cast<int>(rows_[i].resource_name.length()));
        
        // Print Allocation Status
        SetTextColor(hdc, rows_[i].status_color);
        TextOutW(hdc, rowRc.left + 85, rowRc.top + 2, rows_[i].status.c_str(), static_cast<int>(rows_[i].status.length()));
        
        // Draw grid divider
        HPEN hGridPen = CreatePen(PS_SOLID, 1, RGB(33, 38, 45)); // Slate separator
        HPEN oldPen = (HPEN)SelectObject(hdc, hGridPen);
        MoveToEx(hdc, listRc.left + 1, row_y + row_h, NULL);
        LineTo(hdc, listRc.right - 1, row_y + row_h);
        SelectObject(hdc, oldPen);
        DeleteObject(hGridPen);
        
        row_y += row_h;
    }
}

} // namespace nexus_os::ui

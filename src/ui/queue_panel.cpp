#include "nexus_os/ui/queue_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/kernel.hpp"

namespace nexus_os::ui {

void QueuePanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("queues").to_rect();
}

void QueuePanel::update() {
    auto& k = core::Kernel::get_instance();
    
    // Get ready processes
    ready_procs_.clear();
    auto sched = k.get_active_scheduler();
    if (sched) {
        auto ready_q = sched->get_ready_queue();
        for (const auto& p : ready_q) {
            if (p->state == core::ProcessState::READY) {
                std::string label = p->name + " (PID " + std::to_string(p->pid) + ")";
                ready_procs_.push_back(std::wstring(label.begin(), label.end()));
            }
        }
    }
    
    // Get waiting/blocked processes
    waiting_procs_.clear();
    auto processes = k.get_process_manager().get_all_processes();
    for (const auto& p : processes) {
        if (p->state == core::ProcessState::WAITING || p->state == core::ProcessState::BLOCKED) {
            std::string state_tag = (p->state == core::ProcessState::BLOCKED) ? "Blocked" : "Suspended";
            std::string label = p->name + " (" + state_tag + ")";
            waiting_procs_.push_back(std::wstring(label.begin(), label.end()));
        }
    }
}

void QueuePanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Scheduler Dispatcher Queues", rc_);
    
    int box_w = rc_.right - rc_.left;
    int half_w = (box_w - 30) / 2;
    int item_h = 16;
    
    // ----------------------------------------------------
    // LEFT: Ready List Box
    // ----------------------------------------------------
    RECT readyLabelRc = { rc_.left + 10, rc_.top + 25, rc_.left + 10 + half_w, rc_.top + 40 };
    SetTextColor(hdc, RGB(201, 209, 217)); // Modern off-white
    SetBkMode(hdc, TRANSPARENT);
    TextOutW(hdc, readyLabelRc.left, readyLabelRc.top, L"Ready Processes:", 16);
    
    RECT readyListRc = { rc_.left + 10, rc_.top + 42, rc_.left + 10 + half_w, rc_.bottom - 10 };
    HBRUSH hWhite = CreateSolidBrush(RGB(22, 27, 34)); // Dark canvas background
    FillRect(hdc, &readyListRc, hWhite);
    DeleteObject(hWhite);
    
    // Draw 1px border
    HPEN hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPenBorder = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH oldBrushBorder = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, readyListRc.left, readyListRc.top, readyListRc.right, readyListRc.bottom);
    SelectObject(hdc, oldBrushBorder);
    SelectObject(hdc, oldPenBorder);
    DeleteObject(hBorderPen);
    
    int start_y = readyListRc.top + 2;
    
    if (ready_procs_.empty()) {
        RECT itemRc = { readyListRc.left + 2, start_y, readyListRc.right - 2, start_y + item_h };
        GDIRenderer::draw_list_item(hdc, itemRc, L"(Empty ready queue)", false, RGB(110, 118, 129));
    } else {
        for (size_t i = 0; i < ready_procs_.size(); ++i) {
            if (start_y + item_h >= readyListRc.bottom - 2) break;
            RECT itemRc = { readyListRc.left + 2, start_y, readyListRc.right - 2, start_y + item_h };
            
            GDIRenderer::draw_list_item(hdc, itemRc, ready_procs_[i], false, RGB(88, 166, 255)); // Accent blue
            start_y += item_h;
        }
    }
    
    // ----------------------------------------------------
    // RIGHT: Waiting List Box
    // ----------------------------------------------------
    RECT waitLabelRc = { rc_.left + 20 + half_w, rc_.top + 25, rc_.left + 20 + half_w + half_w, rc_.top + 40 };
    TextOutW(hdc, waitLabelRc.left, waitLabelRc.top, L"Waiting / Blocked:", 18);
    
    RECT waitListRc = { rc_.left + 20 + half_w, rc_.top + 42, rc_.left + 20 + half_w + half_w, rc_.bottom - 10 };
    hWhite = CreateSolidBrush(RGB(22, 27, 34)); // Dark canvas background
    FillRect(hdc, &waitListRc, hWhite);
    DeleteObject(hWhite);
    
    // Draw 1px border
    hBorderPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    oldPenBorder = (HPEN)SelectObject(hdc, hBorderPen);
    oldBrushBorder = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, waitListRc.left, waitListRc.top, waitListRc.right, waitListRc.bottom);
    SelectObject(hdc, oldBrushBorder);
    SelectObject(hdc, oldPenBorder);
    DeleteObject(hBorderPen);
    
    start_y = waitListRc.top + 2;
    if (waiting_procs_.empty()) {
        RECT itemRc = { waitListRc.left + 2, start_y, waitListRc.right - 2, start_y + item_h };
        GDIRenderer::draw_list_item(hdc, itemRc, L"(No waiting processes)", false, RGB(110, 118, 129));
    } else {
        for (size_t i = 0; i < waiting_procs_.size(); ++i) {
            if (start_y + item_h >= waitListRc.bottom - 2) break;
            RECT correctRc = { waitListRc.left + 2, start_y, waitListRc.right - 2, start_y + item_h };
            
            GDIRenderer::draw_list_item(hdc, correctRc, waiting_procs_[i], false, RGB(255, 123, 114)); // Soft danger red
            start_y += item_h;
        }
    }
}

} // namespace nexus_os::ui

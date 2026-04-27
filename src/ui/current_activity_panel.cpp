#include "nexus_os/ui/current_activity_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/ui/animation_engine.hpp"
#include "nexus_os/core/kernel.hpp"

namespace nexus_os::ui {

void CurrentActivityPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("activity").to_rect();
}

void CurrentActivityPanel::update() {}

void CurrentActivityPanel::render(HDC hdc) {
    auto creation_state = AnimationEngine::get_instance().get_creation_anim_state();
    auto run_state = AnimationEngine::get_instance().get_run_state();
    
    GDIRenderer::draw_group_box(hdc, L"Current Activity Tracker", rc_);
    
    int box_w = rc_.right - rc_.left;
    
    if (creation_state.active) {
        // ----------------------------------------------------
        // Creating Process Mode
        // ----------------------------------------------------
        std::wstring title = L"Creating Process: " + std::wstring(creation_state.name.begin(), creation_state.name.end());
        if (creation_state.pid != 0) {
            title += L" (PID " + std::to_wstring(creation_state.pid) + L")";
        }
        
        SetTextColor(hdc, RGB(88, 166, 255)); // Modern Accent Blue
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, rc_.left + 15, rc_.top + 25, title.c_str(), static_cast<int>(title.length()));
        
        // Progress bar
        RECT pBarRc = { rc_.left + 350, rc_.top + 23, rc_.right - 15, rc_.top + 38 };
        double pct = (creation_state.current_step * 100.0) / 8.0;
        GDIRenderer::draw_progress_bar(hdc, pBarRc, pct, RGB(57, 219, 100)); // Success green
        
        // Draw 8 checklists (2 columns)
        int checklist_y = rc_.top + 48;
        
        auto draw_checkbox_step = [&](int sx, int sy, int step_num, const std::wstring& name) {
            RECT chkRc = { sx, sy, sx + 10, sy + 10 };
            
            COLORREF color = RGB(110, 118, 129); // Gray pending
            COLORREF box_color = RGB(22, 27, 34);
            COLORREF border_color = RGB(48, 54, 61);
            
            if (creation_state.current_step > step_num) {
                color = RGB(57, 219, 100); // Green done
                box_color = RGB(57, 219, 100);
                border_color = RGB(57, 219, 100);
            } else if (creation_state.current_step == step_num) {
                color = RGB(88, 166, 255); // Highlight blue active
                box_color = RGB(56, 139, 253);
                border_color = RGB(56, 139, 253);
            }
            
            HBRUSH hBrush = CreateSolidBrush(box_color);
            HPEN hPen = CreatePen(PS_SOLID, 1, border_color);
            HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
            HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBrush);
            
            Rectangle(hdc, chkRc.left, chkRc.top, chkRc.right, chkRc.bottom);
            
            SelectObject(hdc, oldBrush);
            SelectObject(hdc, oldPen);
            DeleteObject(hBrush);
            DeleteObject(hPen);
            
            SetTextColor(hdc, color);
            TextOutW(hdc, sx + 16, sy - 2, name.c_str(), static_cast<int>(name.length()));
        };
        
        draw_checkbox_step(rc_.left + 20, checklist_y, 0, L"Create PCB Metadata");
        draw_checkbox_step(rc_.left + 20, checklist_y + 18, 1, L"Assign System PID");
        draw_checkbox_step(rc_.left + 180, checklist_y, 2, L"Allocate RAM Blocks");
        draw_checkbox_step(rc_.left + 180, checklist_y + 18, 3, L"Commit Memory Map");
        
        draw_checkbox_step(rc_.left + 340, checklist_y, 4, L"Update Process Table");
        draw_checkbox_step(rc_.left + 340, checklist_y + 18, 5, L"Enqueue Ready state");
        draw_checkbox_step(rc_.left + 500, checklist_y, 6, L"Write Event Log");
        draw_checkbox_step(rc_.left + 500, checklist_y + 18, 7, L"Confirm Success");
        
    } else if (run_state.active) {
        // ----------------------------------------------------
        // Simulation Executing Mode
        // ----------------------------------------------------
        auto& k = core::Kernel::get_instance();
        std::string sched_str = core::to_string(k.get_active_scheduler_type());
        std::wstring title = L"Executing CPU Simulation Ticks (Mode: " + std::wstring(sched_str.begin(), sched_str.end()) + L")";
        
        SetTextColor(hdc, RGB(88, 166, 255));
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, rc_.left + 15, rc_.top + 25, title.c_str(), static_cast<int>(title.length()));
        
        // Progress bar
        RECT pBarRc = { rc_.left + 380, rc_.top + 23, rc_.right - 15, rc_.top + 38 };
        double pct = 0.0;
        if (run_state.total_ticks > 0) {
            pct = (run_state.current_tick * 100.0) / run_state.total_ticks;
        }
        GDIRenderer::draw_progress_bar(hdc, pBarRc, pct, RGB(57, 219, 100)); // Success green
        
        // Output details
        int line_y = rc_.top + 48;
        std::wstring active_proc = L"Running on CPU: ";
        if (run_state.running_pid != 0) {
            active_proc += std::wstring(run_state.running_name.begin(), run_state.running_name.end()) + L" (PID " + std::to_wstring(run_state.running_pid) + L")";
        } else {
            active_proc += L"System IDLE";
        }
        SetTextColor(hdc, RGB(201, 209, 217)); // Modern light gray
        TextOutW(hdc, rc_.left + 20, line_y, active_proc.c_str(), static_cast<int>(active_proc.length()));
        
        std::wstring burst_lbl = L"Remaining Burst: " + std::to_wstring(run_state.burst_left) + L" ticks";
        TextOutW(hdc, rc_.left + 350, line_y, burst_lbl.c_str(), static_cast<int>(burst_lbl.length()));
        
        std::string path_ansi = "";
        auto sched = k.get_active_scheduler();
        if (sched) {
            auto ready_q = sched->get_ready_queue();
            int count = 0;
            for (const auto& p : ready_q) {
                if (p->state == core::ProcessState::READY) {
                    if (count > 0) path_ansi += " -> ";
                    path_ansi += p->name;
                    count++;
                }
            }
        }
        if (path_ansi.empty()) path_ansi = "None";
        std::wstring path_w = std::wstring(path_ansi.begin(), path_ansi.end());
        
        std::wstring rq_lbl = L"Ready Queue Schedule Path: " + path_w;
        if (rq_lbl.length() > 80) rq_lbl = rq_lbl.substr(0, 77) + L"...";
        TextOutW(hdc, rc_.left + 20, line_y + 20, rq_lbl.c_str(), static_cast<int>(rq_lbl.length()));
        
    } else {
        // ----------------------------------------------------
        // Simulation Idle Mode (Guidance cards)
        // ----------------------------------------------------
        SetTextColor(hdc, RGB(110, 118, 129)); // Modern dim gray
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, rc_.left + 15, rc_.top + 25, L"Simulation currently Idle / Paused. Waiting for requests...", 59);
        
        int tip_y = rc_.top + 48;
        SetTextColor(hdc, RGB(88, 166, 255)); // Accent Blue
        TextOutW(hdc, rc_.left + 20, tip_y, L"Quick Commands Reference:", 25);
        
        SetTextColor(hdc, RGB(57, 219, 100)); // Success green
        TextOutW(hdc, rc_.left + 30, tip_y + 18, L"create <name> <priority> <burst> <memory>   - Spawn a process", 61);
        TextOutW(hdc, rc_.left + 30, tip_y + 36, L"run <ticks>                                 - Advance schedule clock", 68);
    }
}

} // namespace nexus_os::ui

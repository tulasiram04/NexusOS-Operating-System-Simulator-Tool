#include "nexus_os/ui/cpu_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/core/kernel.hpp"
#include <sstream>

namespace nexus_os::ui {

void CPUPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("cpu").to_rect();
}

void CPUPanel::update() {
    auto& k = core::Kernel::get_instance();
    current_tick_ = k.get_current_tick();
    switch_count_ = k.get_context_switch_count();
    
    std::string sched_str = core::to_string(k.get_active_scheduler_type());
    sched_mode_ = std::wstring(sched_str.begin(), sched_str.end());
    
    // Find running process
    auto processes = k.get_process_manager().get_all_processes();
    std::shared_ptr<process::PCB> running_proc = nullptr;
    for (const auto& p : processes) {
        if (p->state == core::ProcessState::RUNNING) {
            running_proc = p;
            break;
        }
    }
    
    if (running_proc) {
        std::string name_str = running_proc->name;
        running_proc_text_ = std::wstring(name_str.begin(), name_str.end());
        running_pid_ = running_proc->pid;
        total_burst_ = running_proc->total_burst_time;
        burst_left_ = running_proc->burst_time;
    } else {
        running_proc_text_ = L"System IDLE";
        running_pid_ = 0;
        total_burst_ = 0;
        burst_left_ = 0;
    }
    
    // Memory
    uint32_t t_mem = 0, f_mem = 0, faults = 0, hits = 0, misses = 0;
    k.get_memory_manager().get_metrics(t_mem, f_mem, faults, hits, misses);
    total_mem_ = t_mem;
    used_mem_ = t_mem - f_mem;
    mem_pct_ = total_mem_ > 0 ? (used_mem_ * 100) / total_mem_ : 0;
}

void CPUPanel::render(HDC hdc) {
    // 1. Draw classical Windows XP style Group Box
    GDIRenderer::draw_group_box(hdc, L"CPU & Live Simulation Status", rc_);
    
    // 2. Draw vertical dividing line
    int mid_x = rc_.left + (rc_.right - rc_.left) / 2;
    HPEN hPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
    HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
    MoveToEx(hdc, mid_x, rc_.top + 25, NULL);
    LineTo(hdc, mid_x, rc_.bottom - 8);
    SelectObject(hdc, oldPen);
    DeleteObject(hPen);
    
    // 3. Draw Left Column values
    SetTextColor(hdc, RGB(201, 209, 217));
    SetBkMode(hdc, TRANSPARENT);
    
    int text_y = rc_.top + 25;
    std::wstring p_info = L"Process: " + running_proc_text_;
    if (running_pid_ != 0) p_info += L" (PID " + std::to_wstring(running_pid_) + L")";
    TextOutW(hdc, rc_.left + 15, text_y, p_info.c_str(), static_cast<int>(p_info.length()));
    
    std::wstring tick_info = L"Sys Tick: " + std::to_wstring(current_tick_) + L" ticks";
    TextOutW(hdc, rc_.left + 15, text_y + 20, tick_info.c_str(), static_cast<int>(tick_info.length()));
    
    std::wstring burst_info = L"Burst Left: ";
    if (running_pid_ != 0) {
        burst_info += std::to_wstring(burst_left_) + L" / " + std::to_wstring(total_burst_);
    } else {
        burst_info += L"-";
    }
    TextOutW(hdc, rc_.left + 15, text_y + 40, burst_info.c_str(), static_cast<int>(burst_info.length()));
    
    // CPU Progress Bar (modern flat green progress bar)
    RECT pBarRc = { rc_.left + 15, text_y + 65, mid_x - 15, text_y + 79 };
    double cpu_pct = 0.0;
    if (running_pid_ != 0 && total_burst_ > 0) {
        cpu_pct = ((total_burst_ - burst_left_) * 100.0) / total_burst_;
    }
    GDIRenderer::draw_progress_bar(hdc, pBarRc, cpu_pct, RGB(57, 219, 100)); // Modern Success Green
    
    // 4. Draw Right Column values
    std::wstring sw_info = L"Context Switches: " + std::to_wstring(switch_count_);
    TextOutW(hdc, mid_x + 15, text_y, sw_info.c_str(), static_cast<int>(sw_info.length()));
    
    std::wstring mode_info = L"Scheduler: " + sched_mode_;
    TextOutW(hdc, mid_x + 15, text_y + 20, mode_info.c_str(), static_cast<int>(mode_info.length()));
    
    std::wstring mem_info = L"RAM Size: " + std::to_wstring(used_mem_) + L" / " + std::to_wstring(total_mem_) + L" KB";
    TextOutW(hdc, mid_x + 15, text_y + 40, mem_info.c_str(), static_cast<int>(mem_info.length()));
    
    // Memory Progress Bar
    RECT mBarRc = { mid_x + 15, text_y + 65, rc_.right - 15, text_y + 79 };
    GDIRenderer::draw_progress_bar(hdc, mBarRc, mem_pct_, RGB(56, 139, 253)); // Modern Accent Blue
}

} // namespace nexus_os::ui

#include "nexus_os/ui/memory_panel.hpp"
#include "nexus_os/ui/layout_manager.hpp"
#include "nexus_os/ui/gdi_renderer.hpp"
#include "nexus_os/ui/animation_engine.hpp"
#include "nexus_os/core/kernel.hpp"

namespace nexus_os::ui {

void MemoryPanel::layout() {
    rc_ = LayoutManager::get_instance().get_panel_rect("memory").to_rect();
}

void MemoryPanel::update() {
    auto& k = core::Kernel::get_instance();
    auto& mm = k.get_memory_manager();
    
    uint32_t page_faults = 0, tlb_hits = 0, tlb_misses = 0;
    mm.get_metrics(total_mem_, free_mem_, page_faults, tlb_hits, tlb_misses);
    
    cells_.clear();
    cells_.assign(64, std::make_pair(-1, RGB(255, 255, 255))); // Free cluster is white
    
    auto partitions = mm.get_partitions();
    auto creation_state = AnimationEngine::get_instance().get_creation_anim_state();
    
    if (total_mem_ > 0) {
        for (const auto& block : partitions) {
            if (block.allocated) {
                int start_cell = (block.start_addr * 64) / total_mem_;
                int end_cell = ((block.start_addr + block.size) * 64) / total_mem_;
                
                if (start_cell < 0) start_cell = 0;
                if (end_cell > 64) end_cell = 64;
                
                COLORREF block_color = RGB(0, 128, 255); // Default blue
                int color_idx = block.pid % 4;
                if (color_idx == 0) block_color = RGB(34, 177, 76); // Green
                else if (color_idx == 1) block_color = RGB(255, 127, 39); // Orange
                else if (color_idx == 2) block_color = RGB(0, 162, 232); // Cyan
                else block_color = RGB(163, 73, 164); // Purple
                
                // If it is the process currently allocating in step 2, show growth animation!
                if (creation_state.active && creation_state.current_step == 2 && block.pid == creation_state.pid) {
                    static int anim_step = 0;
                    anim_step = (anim_step + 1) % 4;
                    
                    int target_cells = end_cell - start_cell;
                    int active_cells = (target_cells * (anim_step + 1)) / 4;
                    end_cell = start_cell + active_cells;
                    block_color = RGB(255, 215, 0); // Gold during allocation!
                }
                
                for (int i = start_cell; i < end_cell; ++i) {
                    cells_[i] = std::make_pair(block.pid, block_color);
                }
            }
        }
    }
}

void MemoryPanel::render(HDC hdc) {
    GDIRenderer::draw_group_box(hdc, L"Segmented Physical Memory cluster Map (Disk Defragmenter Style)", rc_);
    
    // Draw the 8x8 cell grid (centered)
    int box_w = rc_.right - rc_.left;
    
    // Each block size: 24x12 pixels. Total 192x96 pixels.
    int grid_w = 24 * 8; // 192
    int grid_h = 12 * 8; // 96
    
    RECT gridRc = {
        rc_.left + (box_w - grid_w) / 2,
        rc_.top + 26,
        rc_.left + (box_w - grid_w) / 2 + grid_w + 4,
        rc_.top + 26 + grid_h + 4
    };
    
    GDIRenderer::draw_defrag_map(hdc, gridRc, cells_, 8);
    
    // Draw Legend
    int legend_y = rc_.top + 142;
    
    // Draw color square blocks
    auto draw_legend_item = [&](int lx, COLORREF color, const std::wstring& label) {
        HBRUSH hBrush = CreateSolidBrush(color);
        RECT colorRc = { lx, legend_y, lx + 12, legend_y + 12 };
        FillRect(hdc, &colorRc, hBrush);
        DeleteObject(hBrush);
        
        // Draw frame border around square
        HPEN hPen = CreatePen(PS_SOLID, 1, RGB(48, 54, 61));
        HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
        FrameRect(hdc, &colorRc, (HBRUSH)GetStockObject(NULL_BRUSH));
        SelectObject(hdc, oldPen);
        DeleteObject(hPen);
        
        SetTextColor(hdc, RGB(201, 209, 217)); // Modern light gray text
        SetBkMode(hdc, TRANSPARENT);
        TextOutW(hdc, lx + 18, legend_y - 1, label.c_str(), static_cast<int>(label.length()));
    };
    
    draw_legend_item(rc_.left + 15, RGB(34, 177, 76), L"Allocated");
    draw_legend_item(rc_.left + 110, RGB(255, 215, 0), L"Processing");
    draw_legend_item(rc_.left + 210, RGB(33, 38, 45), L"Free Cluster"); // Match the theme's free cluster color
}

} // namespace nexus_os::ui

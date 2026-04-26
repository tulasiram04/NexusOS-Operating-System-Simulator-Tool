#include "nexus_os/ui/animation_engine.hpp"
#include "nexus_os/core/logger.hpp"
#include "nexus_os/shell/shell.hpp"
#include "nexus_os/ui/theme_manager.hpp"
#include <thread>
#include <chrono>
#include <iostream>
#include <sstream>

namespace nexus_os::ui {

AnimationEngine& AnimationEngine::get_instance() {
    static AnimationEngine instance;
    return instance;
}

AnimationEngine::AnimationEngine() {}

/*
void AnimationEngine::play_bios_boot_animation(RenderEngine& engine) {
    Theme theme = ThemeManager::get_instance().get_current_theme();
    engine.clear();
    
    // Centered Box coordinates
    int bx = 20, by = 8, bw = 80, bh = 14;
    engine.draw_box(bx, by, bw, bh, "", theme.panel_border);
    
    // Draw centered title
    std::string title = "NEXUSOS BIOS v3.0 - BOOT SEQUENCE";
    engine.draw_text(bx + (bw - static_cast<int>(title.length())) / 2, by + 1, title, theme.text_accent);
    
    // Draw divider inside box
    for (int col = 1; col < bw - 1; ++col) {
        engine.draw_character(bx + col, by + 2, "─", theme.panel_border);
        engine.draw_character(bx + col, by + 11, "─", theme.panel_border);
    }
    engine.draw_character(bx, by + 2, "├", theme.panel_border);
    engine.draw_character(bx + bw - 1, by + 2, "┤", theme.panel_border);
    engine.draw_character(bx, by + 11, "├", theme.panel_border);
    engine.draw_character(bx + bw - 1, by + 11, "┤", theme.panel_border);
    
    engine.flush();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    int start_y = by + 4;
    auto load_module = [&](const std::string& desc, int delay) {
        engine.draw_text(bx + 4, start_y, desc, theme.text_normal);
        
        // Print progress bars dynamically (10 steps)
        for (int step = 0; step <= 10; ++step) {
            std::string blocks = "";
            for (int b = 0; b < step; ++b) blocks += "█";
            for (int b = step; b < 10; ++b) blocks += "░";
            
            std::stringstream ss;
            ss << "[" << blocks << "] " << (step * 10) << "%";
            engine.draw_text(bx + 35, start_y, ss.str(), theme.success);
            engine.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(delay / 20));
        }
        
        // Draw the [ OK ] tag at the end of the line
        engine.draw_text(bx + 55, start_y, "  [ OK ]  ", theme.success);
        engine.flush();
        start_y++;
    };
    
    load_module("Initializing Kernel     ", 120);
    load_module("Loading Memory Manager   ", 100);
    load_module("Loading Scheduler        ", 100);
    load_module("Loading File System      ", 80);
    load_module("Loading Security         ", 80);
    load_module("Loading Logger           ", 60);
    load_module("Loading Monitor          ", 120);
    
    // Bottom status ready line
    engine.draw_text(bx + 4, by + 12, "SYSTEM READY. Starting NexusOS Control Center...", theme.success);
    engine.flush();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
}

void AnimationEngine::play_process_creation_animation(RenderEngine& engine, const std::string& name, int pid, int memory_size) {
    auto& logger = core::Logger::get_instance();
    auto* shell = shell::Shell::get_instance();
    
    auto step = [&](const std::string& desc, int delay_ms) {
        logger.log(core::LogSeverity::INFO, "Kernel", desc);
        if (shell) shell->trigger_notification(desc);
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
    };
    
    step("Creating PCB structure for " + name + "...", 150);
    step("Assigning system Process ID (PID " + std::to_string(pid) + ")...", 150);
    step("Allocating " + std::to_string(memory_size) + "K physical RAM blocks...", 200);
    step("Updating internal kernel Memory Allocation Tables...", 150);
    step("Registering process in global PCB scheduler queue...", 150);
    
    if (shell) {
        shell->trigger_notification("Process " + name + " Created Successfully");
    }
}

void AnimationEngine::play_context_switch_animation(RenderEngine& engine, int from_pid, int to_pid) {
    auto& logger = core::Logger::get_instance();
    std::string from_str = (from_pid == -1 ? "IDLE" : "PID " + std::to_string(from_pid));
    std::string to_str = (to_pid == -1 ? "IDLE" : "PID " + std::to_string(to_pid));
    
    logger.log(core::LogSeverity::INFO, "Scheduler", "Context Switch: Saving state of " + from_str);
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    logger.log(core::LogSeverity::INFO, "Scheduler", "Context Switch: Loading state of " + to_str);
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
}
*/

void AnimationEngine::start_creation_anim(const std::string& name, int priority, int burst, int memory) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    creation_state_.active = true;
    creation_state_.name = name;
    creation_state_.pid = 0;
    creation_state_.priority = priority;
    creation_state_.burst = burst;
    creation_state_.memory = memory;
    creation_state_.current_step = 0;
    creation_state_.error_msg = "";
}

void AnimationEngine::set_creation_step(int step, int pid) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    creation_state_.current_step = step;
    if (pid != 0) {
        creation_state_.pid = pid;
    }
}

void AnimationEngine::stop_creation_anim() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    creation_state_.active = false;
}

void AnimationEngine::abort_creation_anim(const std::string& err_msg) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    creation_state_.active = false;
    creation_state_.error_msg = err_msg;
}

CreationAnimState AnimationEngine::get_creation_anim_state() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return creation_state_;
}

void AnimationEngine::set_run_state(bool active, int current_tick, int total_ticks, const std::string& name, int pid, int burst) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    run_state_.active = active;
    run_state_.current_tick = current_tick;
    run_state_.total_ticks = total_ticks;
    run_state_.running_name = name;
    run_state_.running_pid = pid;
    run_state_.burst_left = burst;
}

RunAnimState AnimationEngine::get_run_state() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return run_state_;
}

} // namespace nexus_os::ui

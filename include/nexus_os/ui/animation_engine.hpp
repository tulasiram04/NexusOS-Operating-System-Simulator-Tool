#ifndef NEXUS_OS_ANIMATION_ENGINE_HPP
#define NEXUS_OS_ANIMATION_ENGINE_HPP

#include "nexus_os/ui/render_engine.hpp"
#include <string>
#include <mutex>

namespace nexus_os::ui {

struct CreationAnimState {
    bool active = false;
    std::string name;
    int pid = 0;
    int priority = 0;
    int burst = 0;
    int memory = 0;
    int current_step = 0; // 0..8
    std::string error_msg = "";
};

struct RunAnimState {
    bool active = false;
    int current_tick = 0;
    int total_ticks = 0;
    std::string running_name = "";
    int running_pid = 0;
    int burst_left = 0;
};

class AnimationEngine {
public:
    static AnimationEngine& get_instance();
    
    // void play_bios_boot_animation(RenderEngine& engine);
    // void play_process_creation_animation(RenderEngine& engine, const std::string& name, int pid, int memory_size);
    // void play_context_switch_animation(RenderEngine& engine, int from_pid, int to_pid);
    
    // Asynchronous creation animation states
    void start_creation_anim(const std::string& name, int priority, int burst, int memory);
    void set_creation_step(int step, int pid = 0);
    void stop_creation_anim();
    void abort_creation_anim(const std::string& err_msg);
    CreationAnimState get_creation_anim_state();
    
    // Asynchronous run simulation states
    void set_run_state(bool active, int current_tick = 0, int total_ticks = 0, const std::string& name = "", int pid = 0, int burst = 0);
    RunAnimState get_run_state();
    
private:
    AnimationEngine();
    
    CreationAnimState creation_state_;
    RunAnimState run_state_;
    std::mutex state_mutex_;
};

} // namespace nexus_os::ui

#endif // NEXUS_OS_ANIMATION_ENGINE_HPP

#include "nexus_os/thread/thread_manager.hpp"
#include "nexus_os/core/logger.hpp"
#include <iostream>

namespace nexus_os::threads {

ThreadManager& ThreadManager::get_instance() {
    static ThreadManager instance;
    return instance;
}

ThreadManager::~ThreadManager() {
    stop_all_threads();
}

void ThreadManager::start_system_thread(const std::string& name, std::function<void(std::atomic<bool>&)> func) {
    std::lock_guard<std::mutex> lock(threads_mutex_);
    
    // Stop duplicate if exists
    for (auto& st : system_threads_) {
        if (st->name == name) {
            st->is_running = false;
            if (st->thread_obj.joinable()) {
                st->thread_obj.join();
            }
            st->is_running = true;
            st->thread_obj = std::thread(func, std::ref(st->is_running));
            core::Logger::get_instance().log(core::LogSeverity::INFO, "ThreadManager", "Restarted daemon thread: " + name);
            return;
        }
    }
    
    auto sys_thread = std::make_shared<SystemThread>();
    sys_thread->name = name;
    sys_thread->is_running = true;
    sys_thread->thread_obj = std::thread(func, std::ref(sys_thread->is_running));
    
    system_threads_.push_back(sys_thread);
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ThreadManager", "Started system daemon thread: " + name);
}

void ThreadManager::stop_all_threads() {
    std::lock_guard<std::mutex> lock(threads_mutex_);
    
    // Signal shutdown to all running loops
    for (auto& st : system_threads_) {
        st->is_running = false;
    }
    
    // Join threads
    for (auto& st : system_threads_) {
        if (st->thread_obj.joinable()) {
            st->thread_obj.join();
            core::Logger::get_instance().log(core::LogSeverity::INFO, "ThreadManager", "Stopped daemon thread: " + st->name);
        }
    }
    
    system_threads_.clear();
}

void ThreadManager::list_threads() const {
    std::lock_guard<std::mutex> lock(threads_mutex_);
    std::cout << "Active OS Daemon Threads:\n";
    std::cout << "-----------------------------------\n";
    if (system_threads_.empty()) {
        std::cout << "  No active daemon threads.\n";
    } else {
        for (const auto& st : system_threads_) {
            std::cout << "  - Name: " << st->name << " [RUNNING]\n";
        }
    }
    std::cout << "-----------------------------------\n";
}

std::vector<std::string> ThreadManager::get_running_thread_names() const {
    std::lock_guard<std::mutex> lock(threads_mutex_);
    std::vector<std::string> names;
    for (const auto& st : system_threads_) {
        names.push_back(st->name);
    }
    return names;
}

} // namespace nexus_os::threads

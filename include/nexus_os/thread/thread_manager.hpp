#ifndef NEXUS_OS_THREAD_MANAGER_HPP
#define NEXUS_OS_THREAD_MANAGER_HPP

#include <vector>
#include <thread>
#include <mutex>
#include <string>
#include <functional>
#include <atomic>
#include <memory>

namespace nexus_os::threads {

struct SystemThread {
    std::string name;
    std::thread thread_obj;
    std::atomic<bool> is_running;
};

class ThreadManager {
public:
    static ThreadManager& get_instance();
    
    // Starts a generic system thread, passing it a reference to its run flag
    void start_system_thread(const std::string& name, std::function<void(std::atomic<bool>&)> func);
    void stop_all_threads();
    void list_threads() const;
    
    std::vector<std::string> get_running_thread_names() const;
    
private:
    ThreadManager() = default;
    ~ThreadManager();
    
    ThreadManager(const ThreadManager&) = delete;
    ThreadManager& operator=(const ThreadManager&) = delete;
    
    mutable std::mutex threads_mutex_;
    std::vector<std::shared_ptr<SystemThread>> system_threads_;
};

} // namespace nexus_os::threads

#endif // NEXUS_OS_THREAD_MANAGER_HPP

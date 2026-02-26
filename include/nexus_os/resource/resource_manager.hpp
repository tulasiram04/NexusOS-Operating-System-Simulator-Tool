#ifndef NEXUS_OS_RESOURCE_MANAGER_HPP
#define NEXUS_OS_RESOURCE_MANAGER_HPP

#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <cstdint>

namespace nexus_os::resource {

// Simulated Semaphore for OS processes
class Semaphore {
public:
    explicit Semaphore(int value = 1) : count_(value) {}
    
    void wait();
    void signal();
    int get_count() const { return count_; }
    
private:
    int count_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

// Simulated Mutex for OS processes
class Mutex {
public:
    Mutex() : locked_(false), owner_pid_(-1) {}
    
    bool lock(int pid);
    void unlock(int pid);
    bool is_locked() const { return locked_; }
    int get_owner() const { return owner_pid_; }
    
private:
    bool locked_;
    int owner_pid_;
    std::mutex mtx_;
    std::condition_variable cv_;
};

class ResourceManager {
public:
    ResourceManager();
    
    void init();
    
    // Core Resource Management
    void register_resource(const std::string& name, uint32_t total);
    bool request_resources(int pid, const std::unordered_map<std::string, uint32_t>& request);
    void release_resources(int pid, const std::unordered_map<std::string, uint32_t>& release);
    void release_all_resources(int pid);
    
    // Getters for Banker's Algorithm
    std::unordered_map<std::string, uint32_t> get_total_resources() const;
    std::unordered_map<std::string, uint32_t> get_available_resources() const;
    std::unordered_map<int, std::unordered_map<std::string, uint32_t>> get_allocation_matrix() const;
    std::unordered_map<int, std::unordered_map<std::string, uint32_t>> get_request_matrix() const;
    
    std::string get_resource_status_table() const;
    
private:
    mutable std::mutex resource_mutex_;
    
    std::unordered_map<std::string, uint32_t> total_resources_;
    std::unordered_map<std::string, uint32_t> available_resources_;
    
    // Matrices: Process PID -> Resource Name -> Count
    std::unordered_map<int, std::unordered_map<std::string, uint32_t>> allocation_;
    std::unordered_map<int, std::unordered_map<std::string, uint32_t>> request_;
};

} // namespace nexus_os::resource

#endif // NEXUS_OS_RESOURCE_MANAGER_HPP

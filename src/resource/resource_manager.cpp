#include "nexus_os/resource/resource_manager.hpp"
#include "nexus_os/core/logger.hpp"
#include "nexus_os/utils/helpers.hpp"
#include <sstream>
#include <iomanip>

namespace nexus_os::resource {

// Semaphore implementation
void Semaphore::wait() {
    std::unique_lock<std::mutex> lock(mtx_);
    cv_.wait(lock, [this]() { return count_ > 0; });
    count_--;
}

void Semaphore::signal() {
    std::lock_guard<std::mutex> lock(mtx_);
    count_++;
    cv_.notify_one();
}

// Mutex implementation
bool Mutex::lock(int pid) {
    std::unique_lock<std::mutex> lock(mtx_);
    cv_.wait(lock, [this, pid]() { return !locked_ || owner_pid_ == pid; });
    locked_ = true;
    owner_pid_ = pid;
    return true;
}

void Mutex::unlock(int pid) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (locked_ && owner_pid_ == pid) {
        locked_ = false;
        owner_pid_ = -1;
        cv_.notify_one();
    }
}

// ResourceManager implementation
ResourceManager::ResourceManager() {}

void ResourceManager::init() {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    total_resources_.clear();
    available_resources_.clear();
    allocation_.clear();
    request_.clear();
    
    // Register default hardware resources
    total_resources_["Printer"] = 3;
    total_resources_["Scanner"] = 2;
    total_resources_["CPU_Core"] = 4;
    total_resources_["Disk_Drive"] = 2;
    total_resources_["Net_Card"] = 2;
    
    available_resources_ = total_resources_;
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ResourceManager", "Initialized System Resources.");
}

void ResourceManager::register_resource(const std::string& name, uint32_t total) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    total_resources_[name] = total;
    available_resources_[name] = total;
}

bool ResourceManager::request_resources(int pid, const std::unordered_map<std::string, uint32_t>& request) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    // Check if the request exceeds available resources
    for (const auto& [res_name, req_cnt] : request) {
        auto total_it = total_resources_.find(res_name);
        if (total_it == total_resources_.end()) {
            return false; // Resource type doesn't exist
        }
        
        auto avail_it = available_resources_.find(res_name);
        if (avail_it == available_resources_.end() || avail_it->second < req_cnt) {
            // Block state requested
            for (const auto& [r_name, r_cnt] : request) {
                request_[pid][r_name] = r_cnt;
            }
            return false; // Insufficient resources
        }
    }
    
    // Allocation is safe to allocate immediately (Optimistic allocation. Banker's check can override)
    for (const auto& [res_name, req_cnt] : request) {
        available_resources_[res_name] -= req_cnt;
        allocation_[pid][res_name] += req_cnt;
    }
    
    // Clear pending requests for this PID if satisfied
    request_.erase(pid);
    
    std::stringstream ss;
    ss << "Allocated resources to PID " << pid << ": ";
    for (const auto& [name, cnt] : request) {
        ss << name << "(" << cnt << ") ";
    }
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ResourceManager", ss.str());
    
    return true;
}

void ResourceManager::release_resources(int pid, const std::unordered_map<std::string, uint32_t>& release) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    
    for (const auto& [res_name, rel_cnt] : release) {
        auto alloc_it = allocation_[pid].find(res_name);
        if (alloc_it != allocation_[pid].end()) {
            uint32_t actual_rel = std::min(alloc_it->second, rel_cnt);
            alloc_it->second -= actual_rel;
            available_resources_[res_name] += actual_rel;
            
            if (alloc_it->second == 0) {
                allocation_[pid].erase(alloc_it);
            }
        }
    }
    
    std::stringstream ss;
    ss << "Released resources from PID " << pid << ": ";
    for (const auto& [name, cnt] : release) {
        ss << name << "(" << cnt << ") ";
    }
    core::Logger::get_instance().log(core::LogSeverity::INFO, "ResourceManager", ss.str());
}

void ResourceManager::release_all_resources(int pid) {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    auto it = allocation_.find(pid);
    if (it != allocation_.end()) {
        for (const auto& [res_name, alloc_cnt] : it->second) {
            available_resources_[res_name] += alloc_cnt;
        }
        allocation_.erase(it);
        core::Logger::get_instance().log(core::LogSeverity::INFO, "ResourceManager", 
            "Released all held resources for PID " + std::to_string(pid));
    }
    request_.erase(pid);
}

std::unordered_map<std::string, uint32_t> ResourceManager::get_total_resources() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    return total_resources_;
}

std::unordered_map<std::string, uint32_t> ResourceManager::get_available_resources() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    return available_resources_;
}

std::unordered_map<int, std::unordered_map<std::string, uint32_t>> ResourceManager::get_allocation_matrix() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    return allocation_;
}

std::unordered_map<int, std::unordered_map<std::string, uint32_t>> ResourceManager::get_request_matrix() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    return request_;
}

std::string ResourceManager::get_resource_status_table() const {
    std::lock_guard<std::mutex> lock(resource_mutex_);
    std::stringstream ss;
    ss << "+---------------+---------------+---------------+\n";
    ss << "| Resource Name | Total Blocks  | Free Blocks   |\n";
    ss << "+---------------+---------------+---------------+\n";
    for (const auto& [name, total] : total_resources_) {
        uint32_t avail = available_resources_.at(name);
        ss << "| " << std::left << std::setw(13) << name 
           << " | " << std::setw(13) << total 
           << " | " << std::setw(13) << avail << " |\n";
    }
    ss << "+---------------+---------------+---------------+\n";
    return ss.str();
}

} // namespace nexus_os::resource

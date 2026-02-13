#ifndef NEXUS_OS_DEADLOCK_MANAGER_HPP
#define NEXUS_OS_DEADLOCK_MANAGER_HPP

#include "nexus_os/resource/resource_manager.hpp"
#include <vector>
#include <string>
#include <unordered_map>
#include <mutex>

namespace nexus_os::deadlock {

class DeadlockManager {
public:
    DeadlockManager(resource::ResourceManager& resource_manager);
    
    // Banker's Algorithm
    bool check_safe_state(const std::unordered_map<int, std::unordered_map<std::string, uint32_t>>& max_claims, std::vector<int>& out_safe_sequence);
    
    // Cycle-Detection Deadlock Check
    bool detect_deadlock(std::vector<int>& out_deadlocked_pids);
    
    // Recovery Mechanism
    bool resolve_deadlock(std::vector<int>& out_recovered_pids);
    
    std::string get_rag_visualization() const;
    
private:
    resource::ResourceManager& resource_manager_;
    mutable std::mutex deadlock_mutex_;
    
    bool dfs_detect_cycle(int node, std::unordered_map<int, std::vector<int>>& adj, 
                          std::unordered_map<int, bool>& visited, 
                          std::unordered_map<int, bool>& rec_stack, 
                          std::vector<int>& path, std::vector<int>& cycle_nodes);
};

} // namespace nexus_os::deadlock

#endif // NEXUS_OS_DEADLOCK_MANAGER_HPP

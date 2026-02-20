#include "nexus_os/deadlock/deadlock_manager.hpp"
#include "nexus_os/core/logger.hpp"
#include <algorithm>
#include <sstream>

namespace nexus_os::deadlock {

DeadlockManager::DeadlockManager(resource::ResourceManager& resource_manager) 
    : resource_manager_(resource_manager) {}

bool DeadlockManager::check_safe_state(const std::unordered_map<int, std::unordered_map<std::string, uint32_t>>& max_claims, std::vector<int>& out_safe_sequence) {
    std::lock_guard<std::mutex> lock(deadlock_mutex_);
    out_safe_sequence.clear();
    
    auto avail = resource_manager_.get_available_resources();
    auto allocation = resource_manager_.get_allocation_matrix();
    
    // List of active process PIDs that have allocations or max claims
    std::vector<int> pids;
    for (const auto& [pid, _] : max_claims) {
        pids.push_back(pid);
    }
    for (const auto& [pid, _] : allocation) {
        if (std::find(pids.begin(), pids.end(), pid) == pids.end()) {
            pids.push_back(pid);
        }
    }
    
    if (pids.empty()) return true; // Empty system is safe
    
    // Work = Available
    std::unordered_map<std::string, uint32_t> work = avail;
    // Finish = false for all
    std::unordered_map<int, bool> finish;
    for (int pid : pids) {
        finish[pid] = false;
    }
    
    size_t completed = 0;
    bool progress = true;
    
    while (progress) {
        progress = false;
        
        for (int pid : pids) {
            if (finish[pid]) continue;
            
            // Calculate Need = Max - Allocation
            // If process doesn't declare max claims, assume its need is 0 (or equal to current requests)
            bool can_allocate = true;
            auto claim_it = max_claims.find(pid);
            
            if (claim_it != max_claims.end()) {
                for (const auto& [res_name, max_cnt] : claim_it->second) {
                    uint32_t alloc_cnt = 0;
                    auto alloc_pid_it = allocation.find(pid);
                    if (alloc_pid_it != allocation.end()) {
                        auto res_alloc_it = alloc_pid_it->second.find(res_name);
                        if (res_alloc_it != alloc_pid_it->second.end()) {
                            alloc_cnt = res_alloc_it->second;
                        }
                    }
                    
                    uint32_t need = (max_cnt > alloc_cnt) ? (max_cnt - alloc_cnt) : 0;
                    if (need > work[res_name]) {
                        can_allocate = false;
                        break;
                    }
                }
            }
            
            if (can_allocate) {
                // Simulate process completion
                auto alloc_pid_it = allocation.find(pid);
                if (alloc_pid_it != allocation.end()) {
                    for (const auto& [res_name, alloc_cnt] : alloc_pid_it->second) {
                        work[res_name] += alloc_cnt;
                    }
                }
                
                finish[pid] = true;
                out_safe_sequence.push_back(pid);
                completed++;
                progress = true;
                break; // Start over PID list
            }
        }
    }
    
    bool safe = (completed == pids.size());
    if (safe) {
        std::stringstream ss;
        ss << "Banker's Safety Check -> SAFE. Sequence: ";
        for (int p : out_safe_sequence) ss << p << " ";
        core::Logger::get_instance().log(core::LogSeverity::INFO, "DeadlockManager", ss.str());
    } else {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "DeadlockManager", "Banker's Safety Check -> UNSAFE STATE!");
    }
    
    return safe;
}

bool DeadlockManager::detect_deadlock(std::vector<int>& out_deadlocked_pids) {
    std::lock_guard<std::mutex> lock(deadlock_mutex_);
    out_deadlocked_pids.clear();
    
    auto allocation = resource_manager_.get_allocation_matrix();
    auto request = resource_manager_.get_request_matrix();
    
    // Adjacency list for RAG
    // Processes will use their PIDs (>= 100)
    // Resources will use index IDs (1 to 99) mapped from their names
    std::unordered_map<std::string, int> res_to_id;
    int next_res_id = 1;
    
    auto get_res_id = [&](const std::string& name) {
        if (res_to_id.find(name) == res_to_id.end()) {
            res_to_id[name] = next_res_id++;
        }
        return res_to_id[name];
    };
    
    // Pre-initialize resource IDs
    for (const auto& [_, res_map] : allocation) {
        for (const auto& [name, _] : res_map) { get_res_id(name); }
    }
    for (const auto& [_, res_map] : request) {
        for (const auto& [name, _] : res_map) { get_res_id(name); }
    }
    
    std::unordered_map<int, std::vector<int>> adj;
    
    // 1. Add request edges: Process P -> Resource R (P is waiting for R)
    for (const auto& [pid, req_map] : request) {
        for (const auto& [res_name, cnt] : req_map) {
            if (cnt > 0) {
                adj[pid].push_back(get_res_id(res_name));
            }
        }
    }
    
    // 2. Add allocation edges: Resource R -> Process P (R is allocated to P)
    for (const auto& [pid, alloc_map] : allocation) {
        for (const auto& [res_name, cnt] : alloc_map) {
            if (cnt > 0) {
                adj[get_res_id(res_name)].push_back(pid);
            }
        }
    }
    
    // Track cycles
    std::unordered_map<int, bool> visited;
    std::unordered_map<int, bool> rec_stack;
    std::vector<int> path;
    std::vector<int> cycle_nodes;
    
    bool has_cycle = false;
    for (const auto& [node, _] : adj) {
        if (!visited[node]) {
            if (dfs_detect_cycle(node, adj, visited, rec_stack, path, cycle_nodes)) {
                has_cycle = true;
                break;
            }
        }
    }
    
    if (has_cycle) {
        // Collect process PIDs involved in the cycle
        for (int node : cycle_nodes) {
            if (node >= 100) { // PID range
                out_deadlocked_pids.push_back(node);
            }
        }
        
        // Remove duplicates
        std::sort(out_deadlocked_pids.begin(), out_deadlocked_pids.end());
        out_deadlocked_pids.erase(std::unique(out_deadlocked_pids.begin(), out_deadlocked_pids.end()), out_deadlocked_pids.end());
        
        std::stringstream ss;
        ss << "Deadlock Detected! Vertices: ";
        for (int p : out_deadlocked_pids) ss << "PID(" << p << ") ";
        core::Logger::get_instance().log(core::LogSeverity::CRITICAL, "DeadlockManager", ss.str());
        return true;
    }
    
    return false;
}

bool DeadlockManager::dfs_detect_cycle(int node, std::unordered_map<int, std::vector<int>>& adj, 
                                      std::unordered_map<int, bool>& visited, 
                                      std::unordered_map<int, bool>& rec_stack, 
                                      std::vector<int>& path, std::vector<int>& cycle_nodes) {
    visited[node] = true;
    rec_stack[node] = true;
    path.push_back(node);
    
    for (int neighbor : adj[node]) {
        if (!visited[neighbor]) {
            if (dfs_detect_cycle(neighbor, adj, visited, rec_stack, path, cycle_nodes)) {
                return true;
            }
        } else if (rec_stack[neighbor]) {
            auto it = std::find(path.begin(), path.end(), neighbor);
            if (it != path.end()) {
                cycle_nodes.assign(it, path.end());
            }
            return true;
        }
    }
    
    path.pop_back();
    rec_stack[node] = false;
    return false;
}

bool DeadlockManager::resolve_deadlock(std::vector<int>& out_recovered_pids) {
    out_recovered_pids.clear();
    std::vector<int> deadlocked_pids;
    
    // Recover by terminating deadlocked processes one by one until cycle breaks
    while (detect_deadlock(deadlocked_pids)) {
        if (deadlocked_pids.empty()) break;
        
        // Pick victim process (e.g. first process in cycle)
        int victim = deadlocked_pids.front();
        
        resource_manager_.release_all_resources(victim);
        out_recovered_pids.push_back(victim);
        
        core::Logger::get_instance().log(core::LogSeverity::CRITICAL, "DeadlockManager", 
            "Deadlock Recovery -> Terminating PID " + std::to_string(victim) + " to break deadlock cycle.");
    }
    
    return !out_recovered_pids.empty();
}

std::string DeadlockManager::get_rag_visualization() const {
    std::lock_guard<std::mutex> lock(deadlock_mutex_);
    auto allocation = resource_manager_.get_allocation_matrix();
    auto request = resource_manager_.get_request_matrix();
    
    std::stringstream ss;
    ss << "Resource Allocation Graph (RAG):\n";
    ss << "-----------------------------------\n";
    
    bool empty = true;
    for (const auto& [pid, req_map] : request) {
        for (const auto& [res_name, cnt] : req_map) {
            if (cnt > 0) {
                ss << "  PID " << pid << " ---> Needs resource: " << res_name << "\n";
                empty = false;
            }
        }
    }
    
    for (const auto& [pid, alloc_map] : allocation) {
        for (const auto& [res_name, cnt] : alloc_map) {
            if (cnt > 0) {
                ss << "  " << res_name << " ---> Held by: PID " << pid << " (" << cnt << " units)\n";
                empty = false;
            }
        }
    }
    
    if (empty) {
        ss << "  (Graph is empty. No active resource claims.)\n";
    }
    ss << "-----------------------------------\n";
    return ss.str();
}

} // namespace nexus_os::deadlock

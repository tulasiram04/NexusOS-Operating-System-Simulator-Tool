#ifndef NEXUS_OS_PCB_HPP
#define NEXUS_OS_PCB_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <cstdint>
#include "nexus_os/core/types.hpp"

namespace nexus_os::process {

struct PCB {
    int pid = 0;
    int ppid = 0;
    std::string name;
    core::ProcessState state = core::ProcessState::READY;
    
    uint32_t priority = 5; // Default medium priority (1 highest, 10 lowest)
    
    // CPU burst simulation
    uint32_t burst_time = 0;       // Remaining burst ticks
    uint32_t total_burst_time = 0; // Total required ticks
    uint32_t arrival_time = 0;     // Arrival system tick
    
    int64_t start_time = -1;       // First run tick (-1 = not started)
    uint32_t completion_time = 0;  // Finished tick
    
    // Metrics
    uint32_t waiting_time = 0;
    uint32_t turnaround_time = 0;
    uint32_t response_time = 0;
    
    // Memory attributes
    uint32_t memory_size = 0;      // Memory requested (in KB)
    uint32_t memory_addr = 0;      // Base address allocated in MemoryManager
    
    // Resource properties
    std::unordered_map<std::string, uint32_t> allocated_resources;
    std::string requested_resource = "";
    
    // Process relationships
    std::vector<int> child_pids;
    
    // Virtual Page sequence trace (simulated pages this process accesses)
    std::vector<uint32_t> page_references;
    size_t current_page_ref_idx = 0;
};

} // namespace nexus_os::process

#endif // NEXUS_OS_PCB_HPP

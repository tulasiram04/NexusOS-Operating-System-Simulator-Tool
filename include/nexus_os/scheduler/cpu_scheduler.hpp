#ifndef NEXUS_OS_CPU_SCHEDULER_HPP
#define NEXUS_OS_CPU_SCHEDULER_HPP

#include "nexus_os/process/pcb.hpp"
#include "nexus_os/core/types.hpp"
#include <vector>
#include <memory>

namespace nexus_os::scheduler {

class CPUScheduler {
public:
    virtual ~CPUScheduler() = default;
    
    virtual core::SchedulingAlgorithm get_type() const = 0;
    
    // Inserts process into ready structures
    virtual void add_process(std::shared_ptr<process::PCB> proc) = 0;
    
    // Selects next process to run on CPU
    virtual std::shared_ptr<process::PCB> select_next_process(uint32_t current_tick) = 0;
    
    // Updates internal scheduler tick (e.g. quantum elapsed)
    virtual void tick(uint32_t current_tick) = 0;
    
    virtual bool is_preemptive() const = 0;
    
    // Retrieve list of processes currently waiting in queue
    virtual std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const = 0;
    
    virtual void clear() = 0;
};

} // namespace nexus_os::scheduler

#endif // NEXUS_OS_CPU_SCHEDULER_HPP

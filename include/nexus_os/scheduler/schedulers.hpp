#ifndef NEXUS_OS_SCHEDULERS_HPP
#define NEXUS_OS_SCHEDULERS_HPP

#include "nexus_os/scheduler/cpu_scheduler.hpp"
#include <queue>
#include <algorithm>
#include <iostream>

namespace nexus_os::scheduler {

// 1. First-Come, First-Served (FCFS)
class FCFSScheduler : public CPUScheduler {
public:
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::FCFS; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        queue_.push_back(proc);
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t) override {
        // Remove terminated or blocked processes from the front of queue
        auto it = std::remove_if(queue_.begin(), queue_.end(), [](const auto& p) {
            return p->state == core::ProcessState::TERMINATED || p->state == core::ProcessState::BLOCKED;
        });
        queue_.erase(it, queue_.end());
        
        if (queue_.empty()) return nullptr;
        
        // Return first ready process
        for (auto& p : queue_) {
            if (p->state == core::ProcessState::READY || p->state == core::ProcessState::RUNNING) {
                return p;
            }
        }
        return nullptr;
    }
    
    void tick(uint32_t) override {}
    bool is_preemptive() const override { return false; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        return queue_;
    }
    
    void clear() override { queue_.clear(); }
    
private:
    std::vector<std::shared_ptr<process::PCB>> queue_;
};


// 2. Shortest Job First / Shortest Remaining Time First (SRTF)
class SJFScheduler : public CPUScheduler {
public:
    explicit SJFScheduler(bool preemptive = true) : preemptive_(preemptive) {}
    
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::SJF; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        queue_.push_back(proc);
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t) override {
        auto it = std::remove_if(queue_.begin(), queue_.end(), [](const auto& p) {
            return p->state == core::ProcessState::TERMINATED || p->state == core::ProcessState::BLOCKED;
        });
        queue_.erase(it, queue_.end());
        
        if (queue_.empty()) return nullptr;
        
        // Find process with shortest remaining burst time
        auto best_it = queue_.end();
        for (auto curr_it = queue_.begin(); curr_it != queue_.end(); ++curr_it) {
            if ((*curr_it)->state == core::ProcessState::READY || (*curr_it)->state == core::ProcessState::RUNNING) {
                if (best_it == queue_.end() || (*curr_it)->burst_time < (*best_it)->burst_time) {
                    best_it = curr_it;
                }
            }
        }
        
        if (best_it != queue_.end()) return *best_it;
        return nullptr;
    }
    
    void tick(uint32_t) override {}
    bool is_preemptive() const override { return preemptive_; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        auto temp = queue_;
        std::sort(temp.begin(), temp.end(), [](const auto& a, const auto& b) {
            return a->burst_time < b->burst_time;
        });
        return temp;
    }
    
    void clear() override { queue_.clear(); }
    
private:
    std::vector<std::shared_ptr<process::PCB>> queue_;
    bool preemptive_;
};


// 3. Round Robin (RR)
class RRScheduler : public CPUScheduler {
public:
    explicit RRScheduler(uint32_t quantum = 2) : quantum_(quantum), current_quantum_ticks_(0) {}
    
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::ROUND_ROBIN; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        queue_.push_back(proc);
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t) override {
        // Cleanup finished
        auto it = std::remove_if(queue_.begin(), queue_.end(), [](const auto& p) {
            return p->state == core::ProcessState::TERMINATED || p->state == core::ProcessState::BLOCKED;
        });
        queue_.erase(it, queue_.end());
        
        if (queue_.empty()) {
            active_proc_ = nullptr;
            return nullptr;
        }
        
        // If active process is still running and quantum is not finished, keep running it
        if (active_proc_ && active_proc_->state == core::ProcessState::RUNNING && current_quantum_ticks_ < quantum_) {
            return active_proc_;
        }
        
        // Quantum expired or process blocked/finished -> rotate queue
        if (active_proc_ && (active_proc_->state == core::ProcessState::RUNNING || active_proc_->state == core::ProcessState::READY)) {
            // Find active_proc_ in queue and push it to back
            auto active_it = std::find(queue_.begin(), queue_.end(), active_proc_);
            if (active_it != queue_.end()) {
                queue_.erase(active_it);
                queue_.push_back(active_proc_);
            }
        }
        
        // Find next ready process
        for (auto& p : queue_) {
            if (p->state == core::ProcessState::READY || p->state == core::ProcessState::RUNNING) {
                active_proc_ = p;
                current_quantum_ticks_ = 0; // Reset quantum ticks
                return active_proc_;
            }
        }
        
        active_proc_ = nullptr;
        return nullptr;
    }
    
    void tick(uint32_t) override {
        if (active_proc_) {
            current_quantum_ticks_++;
        }
    }
    
    bool is_preemptive() const override { return true; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        return queue_;
    }
    
    void clear() override {
        queue_.clear();
        active_proc_ = nullptr;
        current_quantum_ticks_ = 0;
    }
    
private:
    std::vector<std::shared_ptr<process::PCB>> queue_;
    uint32_t quantum_;
    uint32_t current_quantum_ticks_;
    std::shared_ptr<process::PCB> active_proc_ = nullptr;
};


// 4. Priority Scheduling (Preemptive or Non-Preemptive)
class PriorityScheduler : public CPUScheduler {
public:
    explicit PriorityScheduler(bool preemptive = true) : preemptive_(preemptive) {}
    
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::PRIORITY; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        queue_.push_back(proc);
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t) override {
        auto it = std::remove_if(queue_.begin(), queue_.end(), [](const auto& p) {
            return p->state == core::ProcessState::TERMINATED || p->state == core::ProcessState::BLOCKED;
        });
        queue_.erase(it, queue_.end());
        
        if (queue_.empty()) return nullptr;
        
        // Priority sorted: smaller priority value = higher priority rank
        auto best_it = queue_.end();
        for (auto curr_it = queue_.begin(); curr_it != queue_.end(); ++curr_it) {
            if ((*curr_it)->state == core::ProcessState::READY || (*curr_it)->state == core::ProcessState::RUNNING) {
                if (best_it == queue_.end() || (*curr_it)->priority < (*best_it)->priority) {
                    best_it = curr_it;
                }
            }
        }
        
        if (best_it != queue_.end()) return *best_it;
        return nullptr;
    }
    
    void tick(uint32_t) override {}
    bool is_preemptive() const override { return preemptive_; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        auto temp = queue_;
        std::sort(temp.begin(), temp.end(), [](const auto& a, const auto& b) {
            return a->priority < b->priority;
        });
        return temp;
    }
    
    void clear() override { queue_.clear(); }
    
private:
    std::vector<std::shared_ptr<process::PCB>> queue_;
    bool preemptive_;
};


// 5. Multilevel Queue (MLQ)
// Queue 0: High Priority Queue (Interactive Processes - priority <= 5) -> Round Robin (quantum=2)
// Queue 1: Low Priority Queue (Batch Processes - priority > 5) -> FCFS
class MLQScheduler : public CPUScheduler {
public:
    MLQScheduler() : q0_rr_(2) {}
    
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::MLQ; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        if (proc->priority <= 5) {
            q0_rr_.add_process(proc);
        } else {
            q1_fcfs_.add_process(proc);
        }
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t current_tick) override {
        // High priority queue runs first
        auto p = q0_rr_.select_next_process(current_tick);
        if (p) return p;
        
        // Otherwise low priority runs
        return q1_fcfs_.select_next_process(current_tick);
    }
    
    void tick(uint32_t current_tick) override {
        q0_rr_.tick(current_tick);
        q1_fcfs_.tick(current_tick);
    }
    
    bool is_preemptive() const override { return true; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        std::vector<std::shared_ptr<process::PCB>> res;
        auto q0 = q0_rr_.get_ready_queue();
        auto q1 = q1_fcfs_.get_ready_queue();
        res.insert(res.end(), q0.begin(), q0.end());
        res.insert(res.end(), q1.begin(), q1.end());
        return res;
    }
    
    void clear() override {
        q0_rr_.clear();
        q1_fcfs_.clear();
    }
    
private:
    RRScheduler q0_rr_;
    FCFSScheduler q1_fcfs_;
};


// 6. Multilevel Feedback Queue (MLFQ)
// Queue 0: Round Robin (Quantum = 2)
// Queue 1: Round Robin (Quantum = 4)
// Queue 2: FCFS
class MLFQScheduler : public CPUScheduler {
public:
    MLFQScheduler() : q0_quantum_(2), q1_quantum_(4), q0_ticks_(0), q1_ticks_(0) {}
    
    core::SchedulingAlgorithm get_type() const override { return core::SchedulingAlgorithm::MLFQ; }
    
    void add_process(std::shared_ptr<process::PCB> proc) override {
        q0_.push_back(proc);
    }
    
    std::shared_ptr<process::PCB> select_next_process(uint32_t current_tick) override {
        // 1. Starvation prevention (Aging): Every 20 ticks, promote all processes in q1 & q2 to q0
        if (current_tick > 0 && current_tick % 20 == 0) {
            for (auto& p : q1_) q0_.push_back(p);
            q1_.clear();
            for (auto& p : q2_) q0_.push_back(p);
            q2_.clear();
        }
        
        // Helper clean-up
        auto cleanup = [](std::vector<std::shared_ptr<process::PCB>>& q) {
            auto it = std::remove_if(q.begin(), q.end(), [](const auto& p) {
                return p->state == core::ProcessState::TERMINATED || p->state == core::ProcessState::BLOCKED;
            });
            q.erase(it, q.end());
        };
        cleanup(q0_);
        cleanup(q1_);
        cleanup(q2_);
        
        // 2. Select from high priority Q0
        if (!q0_.empty()) {
            if (active_proc_ && active_proc_->state == core::ProcessState::RUNNING && active_q_ == 0 && q0_ticks_ < q0_quantum_) {
                return active_proc_; // Keep executing
            }
            
            // Move demoted active process if it was in Q0
            if (active_proc_ && active_q_ == 0 && q0_ticks_ >= q0_quantum_ && active_proc_->state == core::ProcessState::RUNNING) {
                auto active_it = std::find(q0_.begin(), q0_.end(), active_proc_);
                if (active_it != q0_.end()) q0_.erase(active_it);
                q1_.push_back(active_proc_); // Demote to Q1
            }
            
            // Reselect from Q0
            cleanup(q0_);
            if (!q0_.empty()) {
                active_proc_ = q0_.front();
                active_q_ = 0;
                q0_ticks_ = 0;
                return active_proc_;
            }
        }
        
        // 3. Select from Q1
        if (!q1_.empty()) {
            if (active_proc_ && active_proc_->state == core::ProcessState::RUNNING && active_q_ == 1 && q1_ticks_ < q1_quantum_) {
                return active_proc_;
            }
            
            // Move demoted active process if it was in Q1
            if (active_proc_ && active_q_ == 1 && q1_ticks_ >= q1_quantum_ && active_proc_->state == core::ProcessState::RUNNING) {
                auto active_it = std::find(q1_.begin(), q1_.end(), active_proc_);
                if (active_it != q1_.end()) q1_.erase(active_it);
                q2_.push_back(active_proc_); // Demote to Q2
            }
            
            cleanup(q1_);
            if (!q1_.empty()) {
                active_proc_ = q1_.front();
                active_q_ = 1;
                q1_ticks_ = 0;
                return active_proc_;
            }
        }
        
        // 4. Select from Q2
        if (!q2_.empty()) {
            if (active_proc_ && active_proc_->state == core::ProcessState::RUNNING && active_q_ == 2) {
                return active_proc_;
            }
            active_proc_ = q2_.front();
            active_q_ = 2;
            return active_proc_;
        }
        
        active_proc_ = nullptr;
        return nullptr;
    }
    
    void tick(uint32_t) override {
        if (active_proc_) {
            if (active_q_ == 0) q0_ticks_++;
            else if (active_q_ == 1) q1_ticks_++;
        }
    }
    
    bool is_preemptive() const override { return true; }
    
    std::vector<std::shared_ptr<process::PCB>> get_ready_queue() const override {
        std::vector<std::shared_ptr<process::PCB>> res;
        res.insert(res.end(), q0_.begin(), q0_.end());
        res.insert(res.end(), q1_.begin(), q1_.end());
        res.insert(res.end(), q2_.begin(), q2_.end());
        return res;
    }
    
    void clear() override {
        q0_.clear();
        q1_.clear();
        q2_.clear();
        active_proc_ = nullptr;
        q0_ticks_ = 0;
        q1_ticks_ = 0;
    }
    
private:
    std::vector<std::shared_ptr<process::PCB>> q0_; // RR Q0 (Quantum = 2)
    std::vector<std::shared_ptr<process::PCB>> q1_; // RR Q1 (Quantum = 4)
    std::vector<std::shared_ptr<process::PCB>> q2_; // FCFS Q2
    
    uint32_t q0_quantum_;
    uint32_t q1_quantum_;
    uint32_t q0_ticks_;
    uint32_t q1_ticks_;
    
    std::shared_ptr<process::PCB> active_proc_ = nullptr;
    int active_q_ = 0;
};

} // namespace nexus_os::scheduler

#endif // NEXUS_OS_SCHEDULERS_HPP

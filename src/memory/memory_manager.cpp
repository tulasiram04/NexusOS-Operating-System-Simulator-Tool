#include "nexus_os/memory/memory_manager.hpp"
#include "nexus_os/core/logger.hpp"
#include "nexus_os/utils/helpers.hpp"
#include "nexus_os/shell/shell.hpp"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <chrono>
#include <iostream>

namespace nexus_os::memory {

MemoryManager::MemoryManager() : ram_size_kb_(4096), page_size_bytes_(4096), total_frames_(1024) {}

void MemoryManager::init(uint32_t ram_size_kb, uint32_t page_size_bytes) {
    std::lock_guard<std::mutex> lock(mem_mutex_);
    ram_size_kb_ = ram_size_kb;
    page_size_bytes_ = page_size_bytes;
    total_frames_ = (ram_size_kb_ * 1024) / page_size_bytes_;
    
    frame_owner_.assign(total_frames_, -1);
    frame_page_.assign(total_frames_, 0);
    
    // Initialize one large free partition
    partitions_.clear();
    partitions_.push_back(MemoryBlock{0, ram_size_kb_, -1, false});
    
    tlb_.clear();
    page_tables_.clear();
    fifo_queues_.clear();
    segment_tables_.clear();
    
    page_faults_count_ = 0;
    tlb_hits_ = 0;
    tlb_misses_ = 0;
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "MemoryManager", 
        "Initialized memory: " + std::to_string(ram_size_kb_) + " KB RAM with " + std::to_string(total_frames_) + " frames.");
}

bool MemoryManager::allocate_memory(int pid, uint32_t size, core::MemoryAllocationPolicy policy, uint32_t& out_addr) {
    std::lock_guard<std::mutex> lock(mem_mutex_);
    
    // Convert bytes/KB depending on input. Let's assume size is in KB.
    bool success = false;
    switch (policy) {
        case core::MemoryAllocationPolicy::FIRST_FIT:
            success = run_first_fit(pid, size, out_addr);
            break;
        case core::MemoryAllocationPolicy::BEST_FIT:
            success = run_best_fit(pid, size, out_addr);
            break;
        case core::MemoryAllocationPolicy::WORST_FIT:
            success = run_worst_fit(pid, size, out_addr);
            break;
        case core::MemoryAllocationPolicy::BUDDY:
            success = run_buddy_alloc(pid, size, out_addr);
            break;
    }
    
    if (success) {
        if (auto* s = shell::Shell::get_instance()) {
            s->trigger_notification("Memory Allocated (PID " + std::to_string(pid) + ")");
        }
        core::Logger::get_instance().log(core::LogSeverity::INFO, "MemoryManager", 
            "Allocated " + std::to_string(size) + " KB to PID " + std::to_string(pid) + 
            " at address " + std::to_string(out_addr) + " using " + core::to_string(policy));
    } else {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "MemoryManager", 
            "Failed to allocate " + std::to_string(size) + " KB to PID " + std::to_string(pid));
    }
    
    return success;
}

bool MemoryManager::deallocate_memory(int pid) {
    std::lock_guard<std::mutex> lock(mem_mutex_);
    bool found = false;
    
    for (auto& block : partitions_) {
        if (block.allocated && block.pid == pid) {
            block.allocated = false;
            block.pid = -1;
            found = true;
        }
    }
    
    if (found) {
        merge_free_partitions();
        release_pages(pid);
        segment_tables_.erase(pid);
        if (auto* s = shell::Shell::get_instance()) {
            s->trigger_notification("Memory Released (PID " + std::to_string(pid) + ")");
        }
        core::Logger::get_instance().log(core::LogSeverity::INFO, "MemoryManager", 
            "Deallocated memory for PID " + std::to_string(pid));
    }
    
    return found;
}

void MemoryManager::merge_free_partitions() {
    // Standard block merging for contiguous allocation
    for (size_t i = 0; i < partitions_.size() - 1; ) {
        if (!partitions_[i].allocated && !partitions_[i + 1].allocated) {
            partitions_[i].size += partitions_[i + 1].size;
            partitions_.erase(partitions_.begin() + i + 1);
        } else {
            ++i;
        }
    }
}

bool MemoryManager::run_first_fit(int pid, uint32_t size, uint32_t& out_addr) {
    for (size_t i = 0; i < partitions_.size(); ++i) {
        if (!partitions_[i].allocated && partitions_[i].size >= size) {
            uint32_t rem = partitions_[i].size - size;
            if (rem > 0) {
                MemoryBlock rem_block = {partitions_[i].start_addr + size, rem, -1, false};
                partitions_[i].size = size;
                partitions_[i].allocated = true;
                partitions_[i].pid = pid;
                partitions_.insert(partitions_.begin() + i + 1, rem_block);
            } else {
                partitions_[i].allocated = true;
                partitions_[i].pid = pid;
            }
            out_addr = partitions_[i].start_addr;
            return true;
        }
    }
    return false;
}

bool MemoryManager::run_best_fit(int pid, uint32_t size, uint32_t& out_addr) {
    int best_idx = -1;
    uint32_t min_diff = 0xFFFFFFFF;
    
    for (size_t i = 0; i < partitions_.size(); ++i) {
        if (!partitions_[i].allocated && partitions_[i].size >= size) {
            uint32_t diff = partitions_[i].size - size;
            if (diff < min_diff) {
                min_diff = diff;
                best_idx = static_cast<int>(i);
            }
        }
    }
    
    if (best_idx != -1) {
        size_t idx = static_cast<size_t>(best_idx);
        uint32_t rem = partitions_[idx].size - size;
        if (rem > 0) {
            MemoryBlock rem_block = {partitions_[idx].start_addr + size, rem, -1, false};
            partitions_[idx].size = size;
            partitions_[idx].allocated = true;
            partitions_[idx].pid = pid;
            partitions_.insert(partitions_.begin() + idx + 1, rem_block);
        } else {
            partitions_[idx].allocated = true;
            partitions_[idx].pid = pid;
        }
        out_addr = partitions_[idx].start_addr;
        return true;
    }
    return false;
}

bool MemoryManager::run_worst_fit(int pid, uint32_t size, uint32_t& out_addr) {
    int worst_idx = -1;
    uint32_t max_diff = 0;
    
    for (size_t i = 0; i < partitions_.size(); ++i) {
        if (!partitions_[i].allocated && partitions_[i].size >= size) {
            uint32_t diff = partitions_[i].size - size;
            if (diff >= max_diff) {
                max_diff = diff;
                worst_idx = static_cast<int>(i);
            }
        }
    }
    
    if (worst_idx != -1) {
        size_t idx = static_cast<size_t>(worst_idx);
        uint32_t rem = partitions_[idx].size - size;
        if (rem > 0) {
            MemoryBlock rem_block = {partitions_[idx].start_addr + size, rem, -1, false};
            partitions_[idx].size = size;
            partitions_[idx].allocated = true;
            partitions_[idx].pid = pid;
            partitions_.insert(partitions_.begin() + idx + 1, rem_block);
        } else {
            partitions_[idx].allocated = true;
            partitions_[idx].pid = pid;
        }
        out_addr = partitions_[idx].start_addr;
        return true;
    }
    return false;
}

bool MemoryManager::run_buddy_alloc(int pid, uint32_t size, uint32_t& out_addr) {
    // Buddy allocation expects power-of-2 partitions
    uint32_t power = 1;
    while (power < size) {
        power *= 2;
    }
    
    int best_idx = -1;
    for (size_t i = 0; i < partitions_.size(); ++i) {
        if (!partitions_[i].allocated && partitions_[i].size >= power) {
            if (best_idx == -1 || partitions_[i].size < partitions_[best_idx].size) {
                best_idx = static_cast<int>(i);
            }
        }
    }
    
    if (best_idx == -1) return false;
    
    size_t idx = static_cast<size_t>(best_idx);
    while (partitions_[idx].size > power) {
        uint32_t new_size = partitions_[idx].size / 2;
        MemoryBlock b1 = {partitions_[idx].start_addr, new_size, -1, false};
        MemoryBlock b2 = {partitions_[idx].start_addr + new_size, new_size, -1, false};
        
        partitions_.erase(partitions_.begin() + idx);
        partitions_.insert(partitions_.begin() + idx, b2);
        partitions_.insert(partitions_.begin() + idx, b1);
    }
    
    partitions_[idx].allocated = true;
    partitions_[idx].pid = pid;
    out_addr = partitions_[idx].start_addr;
    return true;
}

bool MemoryManager::access_page(int pid, uint32_t page_number, core::PageReplacementAlgorithm replacement_algo, bool write, bool& tlb_hit, bool& page_fault) {
    std::lock_guard<std::mutex> lock(mem_mutex_);
    
    int frame = -1;
    tlb_hit = check_tlb(pid, page_number, frame);
    
    if (tlb_hit) {
        page_fault = false;
        tlb_hits_++;
        // Update page table stats
        auto& pt = page_tables_[pid];
        if (page_number < pt.size()) {
            pt[page_number].referenced = true;
            pt[page_number].dirty |= write;
            pt[page_number].last_accessed_time = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }
        return true;
    }
    
    tlb_misses_++;
    
    auto& pt = page_tables_[pid];
    if (page_number >= pt.size()) {
        pt.resize(page_number + 1);
    }
    
    if (pt[page_number].valid) {
        page_fault = false;
        frame = pt[page_number].frame_number;
        update_tlb(pid, page_number, frame);
        pt[page_number].referenced = true;
        pt[page_number].dirty |= write;
        pt[page_number].last_accessed_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        return true;
    }
    
    // Page Fault!
    page_fault = true;
    page_faults_count_++;
    
    int free_frame = find_free_frame();
    if (free_frame != -1) {
        frame = free_frame;
    } else {
        // Eviction needed
        frame = evict_page(pid, replacement_algo);
    }
    
    if (frame == -1) {
        return false; // Out of memory
    }
    
    // Load page into frame
    frame_owner_[frame] = pid;
    frame_page_[frame] = page_number;
    
    pt[page_number].valid = true;
    pt[page_number].frame_number = frame;
    pt[page_number].referenced = true;
    pt[page_number].dirty = write;
    pt[page_number].last_accessed_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
        
    fifo_queues_[pid].push_back(page_number);
    update_tlb(pid, page_number, frame);
    
    return true;
}

int MemoryManager::find_free_frame() {
    for (size_t i = 0; i < total_frames_; ++i) {
        if (frame_owner_[i] == -1) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int MemoryManager::evict_page(int pid, core::PageReplacementAlgorithm algo) {
    int frame_to_evict = -1;
    int evictee_pid = -1;
    uint32_t evictee_page = 0;
    
    if (algo == core::PageReplacementAlgorithm::FIFO) {
        // FIFO replacement: Find first loaded page for PID, or any process if current has none
        int target_pid = pid;
        if (fifo_queues_[target_pid].empty()) {
            // Find another process with pages loaded
            for (const auto& [other_pid, q] : fifo_queues_) {
                if (!q.empty()) {
                    target_pid = other_pid;
                    break;
                }
            }
        }
        
        if (!fifo_queues_[target_pid].empty()) {
            evictee_page = fifo_queues_[target_pid].front();
            fifo_queues_[target_pid].erase(fifo_queues_[target_pid].begin());
            evictee_pid = target_pid;
            
            auto& pt = page_tables_[evictee_pid];
            frame_to_evict = pt[evictee_page].frame_number;
        }
    } 
    else if (algo == core::PageReplacementAlgorithm::LRU) {
        // LRU replacement: Evict page with oldest last_accessed_time
        int64_t oldest_time = 0x7FFFFFFFFFFFFFFFLL;
        
        for (size_t i = 0; i < total_frames_; ++i) {
            int owner = frame_owner_[i];
            if (owner != -1) {
                uint32_t page = frame_page_[i];
                auto& pt = page_tables_[owner];
                if (pt[page].last_accessed_time < oldest_time) {
                    oldest_time = pt[page].last_accessed_time;
                    frame_to_evict = static_cast<int>(i);
                    evictee_pid = owner;
                    evictee_page = page;
                }
            }
        }
    } 
    else { // OPTIMAL or fallback
        // Optimal mock: choose the highest page index (least likely to be referenced in sequence loops)
        uint32_t max_page = 0;
        for (size_t i = 0; i < total_frames_; ++i) {
            int owner = frame_owner_[i];
            if (owner != -1) {
                uint32_t page = frame_page_[i];
                if (page >= max_page) {
                    max_page = page;
                    frame_to_evict = static_cast<int>(i);
                    evictee_pid = owner;
                    evictee_page = page;
                }
            }
        }
    }
    
    if (frame_to_evict != -1 && evictee_pid != -1) {
        // Invalidate evicted page in page table
        auto& pt = page_tables_[evictee_pid];
        pt[evictee_page].valid = false;
        pt[evictee_page].frame_number = -1;
        
        // Remove from TLB
        auto tlb_it = std::remove_if(tlb_.begin(), tlb_.end(), [evictee_pid, evictee_page](const TLBEntry& e) {
            return e.pid == evictee_pid && e.page_num == evictee_page;
        });
        tlb_.erase(tlb_it, tlb_.end());
        
        // Log eviction
        core::Logger::get_instance().log(core::LogSeverity::INFO, "MemoryManager", 
            "Page Fault Recovery -> Evicted page " + std::to_string(evictee_page) + 
            " of PID " + std::to_string(evictee_pid) + " from Frame " + std::to_string(frame_to_evict));
    }
    
    return frame_to_evict;
}

void MemoryManager::release_pages(int pid) {
    // Free all frames owned by PID
    for (size_t i = 0; i < total_frames_; ++i) {
        if (frame_owner_[i] == pid) {
            frame_owner_[i] = -1;
            frame_page_[i] = 0;
        }
    }
    
    page_tables_.erase(pid);
    fifo_queues_.erase(pid);
    
    // Clear from TLB
    auto tlb_it = std::remove_if(tlb_.begin(), tlb_.end(), [pid](const TLBEntry& e) {
        return e.pid == pid;
    });
    tlb_.erase(tlb_it, tlb_.end());
}

bool MemoryManager::create_segments(int pid, const std::vector<std::pair<std::string, uint32_t>>& segment_sizes) {
    std::lock_guard<std::mutex> lock(mem_mutex_);
    
    // Allocate contiguous partitions for segments
    std::vector<MemorySegment> segments;
    uint32_t base_addr = 0;
    
    for (const auto& [name, sz] : segment_sizes) {
        uint32_t addr = 0;
        // Allocate segment using BEST_FIT internally
        if (!run_best_fit(pid, sz, addr)) {
            return false; // Out of memory to fit segmentations
        }
        segments.push_back(MemorySegment{name, addr, sz, true});
    }
    
    segment_tables_[pid] = segments;
    return true;
}

bool MemoryManager::resolve_segment_addr(int pid, const std::string& segment_name, uint32_t offset, uint32_t& out_phys_addr) const {
    auto it = segment_tables_.find(pid);
    if (it == segment_tables_.end()) return false;
    
    for (const auto& seg : it->second) {
        if (seg.name == segment_name) {
            if (offset < seg.limit) {
                out_phys_addr = seg.base + offset;
                return true;
            }
            return false; // Segmentation Fault (Offset out of bounds!)
        }
    }
    return false;
}

bool MemoryManager::check_tlb(int pid, uint32_t page_num, int& out_frame) {
    for (auto& entry : tlb_) {
        if (entry.pid == pid && entry.page_num == page_num) {
            entry.last_used = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            out_frame = entry.frame_num;
            return true;
        }
    }
    return false;
}

void MemoryManager::update_tlb(int pid, uint32_t page_num, int frame_num) {
    // If already in TLB, update and return
    for (auto& entry : tlb_) {
        if (entry.pid == pid && entry.page_num == page_num) {
            entry.frame_num = frame_num;
            entry.last_used = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            return;
        }
    }
    
    int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
        
    if (tlb_.size() < TLB_SIZE) {
        tlb_.push_back(TLBEntry{pid, page_num, frame_num, now});
    } else {
        // LRU replacement for TLB entries
        size_t oldest_idx = 0;
        int64_t oldest_time = tlb_[0].last_used;
        for (size_t i = 1; i < tlb_.size(); ++i) {
            if (tlb_[i].last_used < oldest_time) {
                oldest_time = tlb_[i].last_used;
                oldest_idx = i;
            }
        }
        tlb_[oldest_idx] = TLBEntry{pid, page_num, frame_num, now};
    }
}

std::string MemoryManager::get_memory_map_visualization() const {
    std::stringstream ss;
    ss << "========================================================\n";
    ss << "                  PHYSICAL MEMORY MAP                   \n";
    ss << "========================================================\n";
    
    // Contiguous blocks
    ss << "Partitions:\n";
    ss << "| Start | Size  | Status | PID  |\n";
    ss << "+-------+-------+--------+------+\n";
    for (const auto& b : partitions_) {
        ss << "| " << std::left << std::setw(5) << b.start_addr 
           << " | " << std::setw(5) << b.size 
           << " | " << std::setw(6) << (b.allocated ? "ALLOC" : "FREE") 
           << " | " << std::setw(4) << (b.allocated ? std::to_string(b.pid) : "-") << " |\n";
    }
    ss << "+-------+-------+--------+------+\n\n";
    
    // Page frame grid visualization (first 64 frames representation)
    ss << "Physical Frames (First 64 Frames Grid: '.'=Free, '#'=Used):\n";
    int row_width = 32;
    for (uint32_t i = 0; i < std::min(total_frames_, 64u); ++i) {
        if (frame_owner_[i] == -1) {
            ss << ".";
        } else {
            ss << "#";
        }
        if ((i + 1) % row_width == 0) {
            ss << "\n";
        }
    }
    ss << "\n";
    return ss.str();
}

void MemoryManager::get_metrics(uint32_t& total_mem, uint32_t& free_mem, uint32_t& page_faults, uint32_t& tlb_hits, uint32_t& tlb_misses) const {
    total_mem = ram_size_kb_;
    
    uint32_t free_part = 0;
    for (const auto& b : partitions_) {
        if (!b.allocated) free_part += b.size;
    }
    
    free_mem = free_part;
    page_faults = page_faults_count_;
    tlb_hits = tlb_hits_;
    tlb_misses = tlb_misses_;
}

} // namespace nexus_os::memory

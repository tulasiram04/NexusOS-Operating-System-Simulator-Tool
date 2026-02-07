#ifndef NEXUS_OS_MEMORY_MANAGER_HPP
#define NEXUS_OS_MEMORY_MANAGER_HPP

#include <vector>
#include <string>
#include <unordered_map>
#include <mutex>
#include <cstdint>
#include "nexus_os/core/types.hpp"

namespace nexus_os::memory {

struct MemorySegment {
    std::string name;
    uint32_t base;
    uint32_t limit;
    bool allocated = false;
};

struct MemoryBlock {
    uint32_t start_addr;
    uint32_t size;
    int pid = -1; // -1 = free
    bool allocated = false;
};

struct PageTableEntry {
    int frame_number = -1; // -1 = not loaded
    bool valid = false;
    bool referenced = false;
    bool dirty = false;
    int64_t last_accessed_time = 0;
};

class MemoryManager {
public:
    MemoryManager();
    void init(uint32_t ram_size_kb, uint32_t page_size_bytes);
    
    // Contiguous Memory Allocation (First Fit, Best Fit, Worst Fit, Buddy)
    bool allocate_memory(int pid, uint32_t size, core::MemoryAllocationPolicy policy, uint32_t& out_addr);
    bool deallocate_memory(int pid);
    
    // Paging & Page Replacement (FIFO, LRU, Optimal)
    bool access_page(int pid, uint32_t page_number, core::PageReplacementAlgorithm replacement_algo, bool write, bool& tlb_hit, bool& page_fault);
    void release_pages(int pid);
    
    // Segmentation
    bool create_segments(int pid, const std::vector<std::pair<std::string, uint32_t>>& segment_sizes);
    bool resolve_segment_addr(int pid, const std::string& segment_name, uint32_t offset, uint32_t& out_phys_addr) const;
    
    // Diagnostics & UI Visuals
    std::string get_memory_map_visualization() const;
    void get_metrics(uint32_t& total_mem, uint32_t& free_mem, uint32_t& page_faults, uint32_t& tlb_hits, uint32_t& tlb_misses) const;
    std::vector<MemoryBlock> get_partitions() const { return partitions_; }
    
private:
    std::mutex mem_mutex_;
    
    uint32_t ram_size_kb_;
    uint32_t page_size_bytes_;
    uint32_t total_frames_;
    
    // Contiguous allocation partitions
    std::vector<MemoryBlock> partitions_;
    
    // Paging structures
    std::vector<int> frame_owner_; // frame_idx -> PID (-1 if free)
    std::vector<uint32_t> frame_page_; // frame_idx -> Virtual Page number
    std::unordered_map<int, std::vector<PageTableEntry>> page_tables_; // PID -> Page Table
    
    // Statistics
    uint32_t page_faults_count_ = 0;
    uint32_t tlb_hits_ = 0;
    uint32_t tlb_misses_ = 0;
    
    // FIFO Queue for page replacement tracking: PID -> queue of loaded page numbers
    std::unordered_map<int, std::vector<uint32_t>> fifo_queues_;
    
    // TLB Entry
    struct TLBEntry {
        int pid;
        uint32_t page_num;
        int frame_num;
        int64_t last_used;
    };
    std::vector<TLBEntry> tlb_;
    const size_t TLB_SIZE = 8;
    
    // Segmentation tables: PID -> list of segments
    std::unordered_map<int, std::vector<MemorySegment>> segment_tables_;
    
    // Partition Merge Helper
    void merge_free_partitions();
    
    // Allocation policies
    bool run_first_fit(int pid, uint32_t size, uint32_t& out_addr);
    bool run_best_fit(int pid, uint32_t size, uint32_t& out_addr);
    bool run_worst_fit(int pid, uint32_t size, uint32_t& out_addr);
    bool run_buddy_alloc(int pid, uint32_t size, uint32_t& out_addr);
    
    int find_free_frame();
    int evict_page(int pid, core::PageReplacementAlgorithm algo);
    void update_tlb(int pid, uint32_t page_num, int frame_num);
    bool check_tlb(int pid, uint32_t page_num, int& out_frame);
};

} // namespace nexus_os::memory

#endif // NEXUS_OS_MEMORY_MANAGER_HPP

#ifndef NEXUS_OS_VFS_HPP
#define NEXUS_OS_VFS_HPP

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <cstdint>

namespace nexus_os::filesystem {

struct VFSNode {
    std::string name;
    bool is_directory;
    std::string owner;
    uint16_t permissions; // Octal permissions e.g., 0755
    uint32_t size;
    std::string content;
    int64_t created_time;
    int64_t modified_time;
    
    std::vector<uint32_t> allocated_blocks;
    
    std::weak_ptr<VFSNode> parent;
    std::unordered_map<std::string, std::shared_ptr<VFSNode>> children;
};

class VFS {
public:
    VFS();
    
    void init(const std::string& disk_path, uint32_t total_blocks = 2048, uint32_t block_size = 512);
    
    // Core API
    bool create_file(const std::string& path, const std::string& content, const std::string& owner);
    bool create_directory(const std::string& path, const std::string& owner);
    bool delete_node(const std::string& path, const std::string& user);
    bool move_node(const std::string& src_path, const std::string& dest_path, const std::string& user);
    bool rename_node(const std::string& path, const std::string& new_name, const std::string& user);
    bool copy_node(const std::string& src_path, const std::string& dest_path, const std::string& user);
    
    std::shared_ptr<VFSNode> read_file(const std::string& path, const std::string& user);
    bool write_file(const std::string& path, const std::string& content, const std::string& user);
    
    std::vector<std::shared_ptr<VFSNode>> search(const std::string& query);
    
    std::string get_tree_view(std::shared_ptr<VFSNode> node = nullptr, int indent = 0) const;
    void get_storage_stats(uint32_t& total_blocks, uint32_t& free_blocks, uint32_t& used_blocks, uint32_t& block_size) const;
    
    std::shared_ptr<VFSNode> get_root() const { return root_; }
    std::shared_ptr<VFSNode> resolve_path(const std::string& path) const;
    
    void save_to_disk();
    
    // Renders physical block distribution
    std::string get_allocation_map_visualization() const;
    
private:
    std::shared_ptr<VFSNode> root_;
    std::string disk_filepath_;
    uint32_t total_blocks_;
    uint32_t block_size_;
    
    std::vector<bool> block_bitmap_; // true = allocated, false = free
    
    void load_from_disk();
    void serialize_node(std::ofstream& file, std::shared_ptr<VFSNode> node);
    std::shared_ptr<VFSNode> deserialize_node(std::ifstream& file, std::shared_ptr<VFSNode> parent);
    
    bool allocate_blocks_for_file(std::shared_ptr<VFSNode> file_node, uint32_t size);
    void free_blocks_for_file(std::shared_ptr<VFSNode> file_node);
    
    std::shared_ptr<VFSNode> find_node_by_path(std::shared_ptr<VFSNode> current, const std::vector<std::string>& parts, size_t index) const;
    bool check_permission(std::shared_ptr<VFSNode> node, const std::string& user, bool write_req) const;
};

} // namespace nexus_os::filesystem

#endif // NEXUS_OS_VFS_HPP

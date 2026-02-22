#include "nexus_os/filesystem/vfs.hpp"
#include "nexus_os/utils/helpers.hpp"
#include "nexus_os/core/logger.hpp"
#include <fstream>
#include <iostream>
#include <chrono>
#include <filesystem>
#include <sstream>

namespace nexus_os::filesystem {

VFS::VFS() : total_blocks_(2048), block_size_(512) {}

void VFS::init(const std::string& disk_path, uint32_t total_blocks, uint32_t block_size) {
    disk_filepath_ = disk_path;
    total_blocks_ = total_blocks;
    block_size_ = block_size;
    
    block_bitmap_.assign(total_blocks_, false);
    
    // Create data directory if not exists
    std::filesystem::path path(disk_filepath_);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    
    if (std::filesystem::exists(disk_filepath_)) {
        load_from_disk();
    } else {
        // Create root
        root_ = std::make_shared<VFSNode>();
        root_->name = "/";
        root_->is_directory = true;
        root_->owner = "admin";
        root_->permissions = 0755;
        root_->size = 0;
        root_->created_time = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        root_->modified_time = root_->created_time;
        
        save_to_disk();
    }
}

std::shared_ptr<VFSNode> VFS::resolve_path(const std::string& path) const {
    if (path.empty()) return nullptr;
    if (path == "/" || path == "\\") return root_;
    
    // Split the path by delimiters '/' and '\'
    std::vector<std::string> parts;
    std::string current_part;
    for (char c : path) {
        if (c == '/' || c == '\\') {
            if (!current_part.empty()) {
                parts.push_back(current_part);
                current_part.clear();
            }
        } else {
            current_part.push_back(c);
        }
    }
    if (!current_part.empty()) {
        parts.push_back(current_part);
    }
    
    std::vector<std::string> clean_parts;
    for (const auto& part : parts) {
        if (part == "." || part.empty()) {
            continue;
        } else if (part == "..") {
            if (!clean_parts.empty()) {
                clean_parts.pop_back();
            }
        } else {
            clean_parts.push_back(part);
        }
    }
    
    return find_node_by_path(root_, clean_parts, 0);
}

std::shared_ptr<VFSNode> VFS::find_node_by_path(std::shared_ptr<VFSNode> current, const std::vector<std::string>& parts, size_t index) const {
    if (!current) return nullptr;
    if (index >= parts.size()) return current;
    
    if (!current->is_directory) return nullptr;
    
    auto it = current->children.find(parts[index]);
    if (it == current->children.end()) {
        return nullptr;
    }
    
    return find_node_by_path(it->second, parts, index + 1);
}

bool VFS::check_permission(std::shared_ptr<VFSNode> node, const std::string& user, bool write_req) const {
    if (user == "admin") return true; // Admin has absolute access
    
    // Simple owner permissions
    if (node->owner == user) {
        // Check owner permission bits (octal 0700 or 0600)
        uint16_t owner_bits = (node->permissions & 0700) >> 6;
        if (write_req) return (owner_bits & 2) != 0; // write permission
        return (owner_bits & 4) != 0; // read permission
    }
    
    // Check others permission bits (octal 0007 or 0006)
    uint16_t other_bits = (node->permissions & 0007);
    if (write_req) return (other_bits & 2) != 0;
    return (other_bits & 4) != 0;
}

bool VFS::create_file(const std::string& path, const std::string& content, const std::string& owner) {
    std::filesystem::path fpath(path);
    std::string filename = fpath.filename().string();
    std::string parent_path = fpath.parent_path().string();
    
    std::shared_ptr<VFSNode> parent_node = resolve_path(parent_path);
    if (!parent_node || !parent_node->is_directory) {
        return false;
    }
    
    if (!check_permission(parent_node, owner, true)) {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "VFS", "Permission denied creating file: " + path);
        return false;
    }
    
    if (parent_node->children.find(filename) != parent_node->children.end()) {
        return false; // Already exists
    }
    
    auto new_file = std::make_shared<VFSNode>();
    new_file->name = filename;
    new_file->is_directory = false;
    new_file->owner = owner;
    new_file->permissions = 0644; // rw-r--r--
    new_file->size = static_cast<uint32_t>(content.length());
    new_file->content = content;
    new_file->created_time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    new_file->modified_time = new_file->created_time;
    new_file->parent = parent_node;
    
    if (!allocate_blocks_for_file(new_file, new_file->size)) {
        core::Logger::get_instance().log(core::LogSeverity::ERR, "VFS", "Failed block allocation: disk space full");
        return false;
    }
    
    parent_node->children[filename] = new_file;
    save_to_disk();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Created file: " + path + " (Size: " + std::to_string(new_file->size) + " bytes)");
    return true;
}

bool VFS::create_directory(const std::string& path, const std::string& owner) {
    std::filesystem::path fpath(path);
    std::string dirname = fpath.filename().string();
    std::string parent_path = fpath.parent_path().string();
    
    std::shared_ptr<VFSNode> parent_node = resolve_path(parent_path);
    if (!parent_node || !parent_node->is_directory) {
        return false;
    }
    
    if (!check_permission(parent_node, owner, true)) {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "VFS", "Permission denied creating dir: " + path);
        return false;
    }
    
    if (parent_node->children.find(dirname) != parent_node->children.end()) {
        return false; // Already exists
    }
    
    auto new_dir = std::make_shared<VFSNode>();
    new_dir->name = dirname;
    new_dir->is_directory = true;
    new_dir->owner = owner;
    new_dir->permissions = 0755; // rwxr-xr-x
    new_dir->size = 0;
    new_dir->created_time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    new_dir->modified_time = new_dir->created_time;
    new_dir->parent = parent_node;
    
    parent_node->children[dirname] = new_dir;
    save_to_disk();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Created directory: " + path);
    return true;
}

bool VFS::delete_node(const std::string& path, const std::string& user) {
    std::shared_ptr<VFSNode> node = resolve_path(path);
    if (!node || node == root_) return false;
    
    if (!check_permission(node, user, true)) {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "VFS", "Permission denied deleting: " + path);
        return false;
    }
    
    std::shared_ptr<VFSNode> parent_node = node->parent.lock();
    if (!parent_node) return false;
    
    // Free blocks recursively if it's a directory
    auto free_node_blocks_rec = [this](auto& self, std::shared_ptr<VFSNode> n) -> void {
        if (!n->is_directory) {
            free_blocks_for_file(n);
        } else {
            for (auto& [_, child] : n->children) {
                self(self, child);
            }
        }
    };
    free_node_blocks_rec(free_node_blocks_rec, node);
    
    parent_node->children.erase(node->name);
    save_to_disk();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Deleted: " + path);
    return true;
}

bool VFS::move_node(const std::string& src_path, const std::string& dest_path, const std::string& user) {
    std::shared_ptr<VFSNode> src_node = resolve_path(src_path);
    if (!src_node || src_node == root_) return false;
    
    std::filesystem::path dpath(dest_path);
    std::string dest_parent_path = dpath.parent_path().string();
    std::string new_name = dpath.filename().string();
    
    std::shared_ptr<VFSNode> dest_parent = resolve_path(dest_parent_path);
    if (!dest_parent || !dest_parent->is_directory) return false;
    
    if (!check_permission(src_node, user, true) || !check_permission(dest_parent, user, true)) {
        return false;
    }
    
    if (dest_parent->children.find(new_name) != dest_parent->children.end()) {
        return false; // Destination already exists
    }
    
    // Remove from old parent
    std::shared_ptr<VFSNode> old_parent = src_node->parent.lock();
    if (old_parent) {
        old_parent->children.erase(src_node->name);
    }
    
    // Update name and parent pointers
    src_node->name = new_name;
    src_node->parent = dest_parent;
    dest_parent->children[new_name] = src_node;
    
    src_node->modified_time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
        
    save_to_disk();
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Moved " + src_path + " -> " + dest_path);
    return true;
}

bool VFS::rename_node(const std::string& path, const std::string& new_name, const std::string& user) {
    std::shared_ptr<VFSNode> node = resolve_path(path);
    if (!node || node == root_) return false;
    
    std::shared_ptr<VFSNode> parent_node = node->parent.lock();
    if (!parent_node) return false;
    
    if (!check_permission(node, user, true)) return false;
    
    if (parent_node->children.find(new_name) != parent_node->children.end()) {
        return false; // Name collision
    }
    
    parent_node->children.erase(node->name);
    node->name = new_name;
    parent_node->children[new_name] = node;
    
    node->modified_time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
        
    save_to_disk();
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Renamed: " + path + " to " + new_name);
    return true;
}

bool VFS::copy_node(const std::string& src_path, const std::string& dest_path, const std::string& user) {
    std::shared_ptr<VFSNode> src_node = resolve_path(src_path);
    if (!src_node || src_node->is_directory) {
        return false; // Simplification: files copy only
    }
    
    std::filesystem::path dpath(dest_path);
    std::string dest_parent_path = dpath.parent_path().string();
    std::string new_name = dpath.filename().string();
    
    std::shared_ptr<VFSNode> dest_parent = resolve_path(dest_parent_path);
    if (!dest_parent || !dest_parent->is_directory) return false;
    
    if (!check_permission(src_node, user, false) || !check_permission(dest_parent, user, true)) {
        return false;
    }
    
    if (dest_parent->children.find(new_name) != dest_parent->children.end()) {
        return false; // Destination collision
    }
    
    return create_file(dest_path, src_node->content, user);
}

std::shared_ptr<VFSNode> VFS::read_file(const std::string& path, const std::string& user) {
    std::shared_ptr<VFSNode> node = resolve_path(path);
    if (!node || node->is_directory) return nullptr;
    
    if (!check_permission(node, user, false)) {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "VFS", "Permission denied reading file: " + path);
        return nullptr;
    }
    
    return node;
}

bool VFS::write_file(const std::string& path, const std::string& content, const std::string& user) {
    std::shared_ptr<VFSNode> node = resolve_path(path);
    if (!node || node->is_directory) return false;
    
    if (!check_permission(node, user, true)) {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "VFS", "Permission denied writing file: " + path);
        return false;
    }
    
    uint32_t new_size = static_cast<uint32_t>(content.length());
    if (!allocate_blocks_for_file(node, new_size)) {
        return false; // Disk full
    }
    
    node->content = content;
    node->size = new_size;
    node->modified_time = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
        
    save_to_disk();
    core::Logger::get_instance().log(core::LogSeverity::INFO, "VFS", "Written file: " + path + " (New size: " + std::to_string(new_size) + " bytes)");
    return true;
}

std::vector<std::shared_ptr<VFSNode>> VFS::search(const std::string& query) {
    std::vector<std::shared_ptr<VFSNode>> results;
    
    auto search_rec = [&results, &query](auto& self, std::shared_ptr<VFSNode> current) -> void {
        if (!current) return;
        if (current->name.find(query) != std::string::npos && current->name != "/") {
            results.push_back(current);
        }
        for (const auto& [_, child] : current->children) {
            self(self, child);
        }
    };
    search_rec(search_rec, root_);
    return results;
}

std::string VFS::get_tree_view(std::shared_ptr<VFSNode> node, int indent) const {
    if (!node) node = root_;
    
    std::stringstream ss;
    for (int i = 0; i < indent; ++i) {
        ss << "  ";
    }
    
    if (node == root_) {
        ss << "/ (root)\n";
    } else {
        ss << (node->is_directory ? "[DIR] " : "[FILE] ") << node->name 
           << " (Owner: " << node->owner << ", Perms: 0" << std::oct << node->permissions << std::dec << ")\n";
    }
    
    for (const auto& [_, child] : node->children) {
        ss << get_tree_view(child, indent + 1);
    }
    return ss.str();
}

void VFS::get_storage_stats(uint32_t& total_blocks, uint32_t& free_blocks, uint32_t& used_blocks, uint32_t& block_size) const {
    total_blocks = total_blocks_;
    block_size = block_size_;
    
    used_blocks = 0;
    for (bool b : block_bitmap_) {
        if (b) used_blocks++;
    }
    free_blocks = total_blocks_ - used_blocks;
}

bool VFS::allocate_blocks_for_file(std::shared_ptr<VFSNode> file_node, uint32_t size) {
    free_blocks_for_file(file_node);
    if (size == 0) return true;
    
    uint32_t needed = (size + block_size_ - 1) / block_size_;
    std::vector<uint32_t> allocated;
    
    for (uint32_t i = 0; i < total_blocks_; ++i) {
        if (!block_bitmap_[i]) {
            allocated.push_back(i);
            if (allocated.size() == needed) break;
        }
    }
    
    if (allocated.size() < needed) {
        return false;
    }
    
    for (uint32_t block : allocated) {
        block_bitmap_[block] = true;
    }
    
    file_node->allocated_blocks = allocated;
    return true;
}

void VFS::free_blocks_for_file(std::shared_ptr<VFSNode> file_node) {
    for (uint32_t block : file_node->allocated_blocks) {
        if (block < total_blocks_) {
            block_bitmap_[block] = false;
        }
    }
    file_node->allocated_blocks.clear();
}

std::string VFS::get_allocation_map_visualization() const {
    std::stringstream ss;
    ss << "Virtual Disk Allocation Map (Total Blocks: " << total_blocks_ << ")\n";
    ss << "Legend: [.] = Free block, [#] = Allocated file block\n\n";
    
    int row_width = 64;
    for (uint32_t i = 0; i < total_blocks_; ++i) {
        if (block_bitmap_[i]) {
            ss << "#";
        } else {
            ss << ".";
        }
        if ((i + 1) % row_width == 0) {
            ss << "\n";
        }
    }
    ss << "\n";
    return ss.str();
}

void VFS::save_to_disk() {
    std::ofstream file(disk_filepath_, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return;
    
    // Write superblock parameters
    file.write(reinterpret_cast<const char*>(&total_blocks_), sizeof(total_blocks_));
    file.write(reinterpret_cast<const char*>(&block_size_), sizeof(block_size_));
    
    serialize_node(file, root_);
    file.close();
}

void VFS::serialize_node(std::ofstream& file, std::shared_ptr<VFSNode> node) {
    // 1. is_directory
    file.write(reinterpret_cast<const char*>(&node->is_directory), sizeof(node->is_directory));
    
    // 2. name
    uint32_t name_len = static_cast<uint32_t>(node->name.length());
    file.write(reinterpret_cast<const char*>(&name_len), sizeof(name_len));
    file.write(node->name.data(), name_len);
    
    // 3. owner
    uint32_t owner_len = static_cast<uint32_t>(node->owner.length());
    file.write(reinterpret_cast<const char*>(&owner_len), sizeof(owner_len));
    file.write(node->owner.data(), owner_len);
    
    // 4. permissions, size, created_time, modified_time
    file.write(reinterpret_cast<const char*>(&node->permissions), sizeof(node->permissions));
    file.write(reinterpret_cast<const char*>(&node->size), sizeof(node->size));
    file.write(reinterpret_cast<const char*>(&node->created_time), sizeof(node->created_time));
    file.write(reinterpret_cast<const char*>(&node->modified_time), sizeof(node->modified_time));
    
    // 5. allocated blocks count + array
    uint32_t blk_cnt = static_cast<uint32_t>(node->allocated_blocks.size());
    file.write(reinterpret_cast<const char*>(&blk_cnt), sizeof(blk_cnt));
    if (blk_cnt > 0) {
        file.write(reinterpret_cast<const char*>(node->allocated_blocks.data()), blk_cnt * sizeof(uint32_t));
    }
    
    if (!node->is_directory) {
        // Write content
        uint32_t cnt_len = static_cast<uint32_t>(node->content.length());
        file.write(reinterpret_cast<const char*>(&cnt_len), sizeof(cnt_len));
        file.write(node->content.data(), cnt_len);
    } else {
        // Write children count and recurse
        uint32_t child_cnt = static_cast<uint32_t>(node->children.size());
        file.write(reinterpret_cast<const char*>(&child_cnt), sizeof(child_cnt));
        for (const auto& [_, child] : node->children) {
            serialize_node(file, child);
        }
    }
}

void VFS::load_from_disk() {
    std::ifstream file(disk_filepath_, std::ios::binary);
    if (!file.is_open()) return;
    
    // Reset allocation bitmap
    block_bitmap_.assign(total_blocks_, false);
    
    file.read(reinterpret_cast<char*>(&total_blocks_), sizeof(total_blocks_));
    file.read(reinterpret_cast<char*>(&block_size_), sizeof(block_size_));
    
    root_ = deserialize_node(file, nullptr);
    file.close();
}

std::shared_ptr<VFSNode> VFS::deserialize_node(std::ifstream& file, std::shared_ptr<VFSNode> parent) {
    auto node = std::make_shared<VFSNode>();
    
    file.read(reinterpret_cast<char*>(&node->is_directory), sizeof(node->is_directory));
    
    // Read name
    uint32_t name_len = 0;
    file.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));
    node->name.resize(name_len);
    file.read(&node->name[0], name_len);
    
    // Read owner
    uint32_t owner_len = 0;
    file.read(reinterpret_cast<char*>(&owner_len), sizeof(owner_len));
    node->owner.resize(owner_len);
    file.read(&node->owner[0], owner_len);
    
    // Read parameters
    file.read(reinterpret_cast<char*>(&node->permissions), sizeof(node->permissions));
    file.read(reinterpret_cast<char*>(&node->size), sizeof(node->size));
    file.read(reinterpret_cast<char*>(&node->created_time), sizeof(node->created_time));
    file.read(reinterpret_cast<char*>(&node->modified_time), sizeof(node->modified_time));
    
    // Read allocated blocks
    uint32_t blk_cnt = 0;
    file.read(reinterpret_cast<char*>(&blk_cnt), sizeof(blk_cnt));
    if (blk_cnt > 0) {
        node->allocated_blocks.resize(blk_cnt);
        file.read(reinterpret_cast<char*>(node->allocated_blocks.data()), blk_cnt * sizeof(uint32_t));
        // Sync block bitmap
        for (uint32_t block : node->allocated_blocks) {
            if (block < total_blocks_) {
                block_bitmap_[block] = true;
            }
        }
    }
    
    node->parent = parent;
    
    if (!node->is_directory) {
        uint32_t cnt_len = 0;
        file.read(reinterpret_cast<char*>(&cnt_len), sizeof(cnt_len));
        node->content.resize(cnt_len);
        file.read(&node->content[0], cnt_len);
    } else {
        uint32_t child_cnt = 0;
        file.read(reinterpret_cast<char*>(&child_cnt), sizeof(child_cnt));
        for (uint32_t i = 0; i < child_cnt; ++i) {
            auto child = deserialize_node(file, node);
            node->children[child->name] = child;
        }
    }
    return node;
}

} // namespace nexus_os::filesystem

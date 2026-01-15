#include "nexus_os/core/config.hpp"
#include "nexus_os/utils/helpers.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>

namespace nexus_os::core {

ConfigManager::ConfigManager() {
    set_defaults();
}

void ConfigManager::set_defaults() {
    config_map_["ram_size_kb"] = "4096";          // 4MB RAM
    config_map_["page_size_bytes"] = "4096";      // 4KB page size
    config_map_["quantum"] = "2";                 // Scheduler time quantum
    config_map_["default_scheduler"] = "ROUND_ROBIN"; // Default CPU scheduling
    config_map_["alloc_policy"] = "FIRST_FIT";    // Default memory allocation
    config_map_["replacement_policy"] = "LRU";    // Default page replacement
    config_map_["os_theme"] = "SAPPHIRE";         // Terminal palette selection
    config_map_["vfs_disk_size_kb"] = "10240";    // 10MB VFS Disk
}

bool ConfigManager::load(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        // Save default config if not found
        save(filepath);
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        line = utils::helpers::trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') {
            continue;
        }
        
        size_t equal_pos = line.find('=');
        if (equal_pos != std::string::npos) {
            std::string key = utils::helpers::trim(line.substr(0, equal_pos));
            std::string val = utils::helpers::trim(line.substr(equal_pos + 1));
            if (!key.empty()) {
                config_map_[key] = val;
            }
        }
    }
    file.close();
    return true;
}

bool ConfigManager::save(const std::string& filepath) {
    // Ensure parent directory exists
    std::filesystem::path path(filepath);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }

    std::ofstream file(filepath);
    if (!file.is_open()) {
        return false;
    }

    file << "# NexusOS Configuration File\n";
    file << "# Generated on: " << utils::helpers::get_current_time_str() << "\n\n";

    for (const auto& [key, val] : config_map_) {
        file << key << " = " << val << "\n";
    }

    file.close();
    return true;
}

std::string ConfigManager::get(const std::string& key, const std::string& default_val) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        return it->second;
    }
    return default_val;
}

void ConfigManager::set(const std::string& key, const std::string& val) {
    config_map_[key] = val;
}

void ConfigManager::print_config() const {
    std::cout << "-----------------------------------\n";
    std::cout << "      NEXUSOS CONFIGURATION        \n";
    std::cout << "-----------------------------------\n";
    for (const auto& [key, val] : config_map_) {
        std::cout << "  " << key << " : " << val << "\n";
    }
    std::cout << "-----------------------------------\n";
}

} // namespace nexus_os::core

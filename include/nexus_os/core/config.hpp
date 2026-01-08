#ifndef NEXUS_OS_CONFIG_HPP
#define NEXUS_OS_CONFIG_HPP

#include <string>
#include <unordered_map>

namespace nexus_os::core {

class ConfigManager {
public:
    ConfigManager();
    bool load(const std::string& filepath);
    bool save(const std::string& filepath);
    std::string get(const std::string& key, const std::string& default_val = "") const;
    void set(const std::string& key, const std::string& val);
    void print_config() const;
    
private:
    std::unordered_map<std::string, std::string> config_map_;
    void set_defaults();
};

} // namespace nexus_os::core

#endif // NEXUS_OS_CONFIG_HPP

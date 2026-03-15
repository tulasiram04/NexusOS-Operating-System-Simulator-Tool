#ifndef NEXUS_OS_COMMAND_HPP
#define NEXUS_OS_COMMAND_HPP

#include <string>
#include <vector>
#include "nexus_os/core/types.hpp"

namespace nexus_os::shell {

class Command {
public:
    Command(const std::string& name, const std::string& desc, core::UserRole min_role)
        : name_(name), desc_(desc), min_role_(min_role) {}
        
    virtual ~Command() = default;
    
    std::string get_name() const { return name_; }
    std::string get_description() const { return desc_; }
    core::UserRole get_min_role() const { return min_role_; }
    
    virtual bool execute(const std::vector<std::string>& args) = 0;
    
protected:
    std::string name_;
    std::string desc_;
    core::UserRole min_role_;
};

} // namespace nexus_os::shell

#endif // NEXUS_OS_COMMAND_HPP

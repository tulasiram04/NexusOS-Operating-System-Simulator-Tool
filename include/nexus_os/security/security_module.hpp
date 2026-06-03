#ifndef NEXUS_OS_SECURITY_MODULE_HPP
#define NEXUS_OS_SECURITY_MODULE_HPP

#include "nexus_os/users/user_manager.hpp"
#include "nexus_os/core/types.hpp"
#include <string>

namespace nexus_os::security {

class SecurityModule {
public:
    SecurityModule(users::UserManager& user_manager);
    
    bool login(const std::string& username, const std::string& password);
    void logout();
    
    bool is_logged_in() const;
    const users::User& get_current_user() const;
    
    // Checks if the current user has the minimum required role
    bool has_permission(core::UserRole required_role) const;
    
    void log_audit_event(const std::string& action, bool success, const std::string& details = "");
    
private:
    users::UserManager& user_manager_;
    users::User current_user_;
    bool logged_in_ = false;
};

} // namespace nexus_os::security

#endif // NEXUS_OS_SECURITY_MODULE_HPP

#include "nexus_os/security/security_module.hpp"
#include "nexus_os/core/logger.hpp"

namespace nexus_os::security {

SecurityModule::SecurityModule(users::UserManager& user_manager) 
    : user_manager_(user_manager) {
    // Default session: GUEST
    current_user_ = users::User{"guest", "", core::UserRole::GUEST};
    logged_in_ = false;
}

bool SecurityModule::login(const std::string& username, const std::string& password) {
    users::User authenticated_user;
    bool success = user_manager_.authenticate(username, password, authenticated_user);
    
    if (success) {
        current_user_ = authenticated_user;
        logged_in_ = true;
        log_audit_event("LOGIN", true, "User: " + username);
        core::Logger::get_instance().log(core::LogSeverity::INFO, "Security", "Successful login for user: " + username);
    } else {
        log_audit_event("LOGIN_FAIL", false, "Attempted User: " + username);
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "Security", "Failed login attempt for user: " + username);
    }
    
    return success;
}

void SecurityModule::logout() {
    if (logged_in_) {
        std::string name = current_user_.username;
        current_user_ = users::User{"guest", "", core::UserRole::GUEST};
        logged_in_ = false;
        log_audit_event("LOGOUT", true, "User: " + name);
        core::Logger::get_instance().log(core::LogSeverity::INFO, "Security", "Logged out user: " + name);
    }
}

bool SecurityModule::is_logged_in() const {
    return logged_in_;
}

const users::User& SecurityModule::get_current_user() const {
    return current_user_;
}

bool SecurityModule::has_permission(core::UserRole required_role) const {
    // Guest role can be accessed by anyone
    if (required_role == core::UserRole::GUEST) return true;
    
    // If not logged in, only GUEST actions are allowed (which is handled above)
    if (!logged_in_) return false;
    
    // Admin has access to all roles
    if (current_user_.role == core::UserRole::ADMIN) return true;
    
    // User can access User and Guest, but not Admin
    if (current_user_.role == core::UserRole::USER) {
        return required_role == core::UserRole::USER;
    }
    
    return false;
}

void SecurityModule::log_audit_event(const std::string& action, bool success, const std::string& details) {
    std::string user_name = logged_in_ ? current_user_.username : "GUEST";
    std::string msg = "Audit -> Action: " + action + 
                      " | Status: " + (success ? "SUCCESS" : "FAILURE") + 
                      " | User: " + user_name + 
                      " | Details: " + details;
                      
    core::Logger::get_instance().log(
        success ? core::LogSeverity::INFO : core::LogSeverity::WARNING,
        "SecurityAudit",
        msg
    );
}

} // namespace nexus_os::security

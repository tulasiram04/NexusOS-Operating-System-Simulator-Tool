#ifndef NEXUS_OS_USER_MANAGER_HPP
#define NEXUS_OS_USER_MANAGER_HPP

#include <string>
#include <vector>
#include <unordered_map>
#include "nexus_os/core/types.hpp"

namespace nexus_os::users {

struct User {
    std::string username;
    std::string password_hash;
    core::UserRole role;
};

class UserManager {
public:
    UserManager();
    
    void init(const std::string& filepath);
    
    bool create_user(const std::string& username, const std::string& password, core::UserRole role);
    bool delete_user(const std::string& username);
    bool change_password(const std::string& username, const std::string& old_pw, const std::string& new_pw);
    
    bool authenticate(const std::string& username, const std::string& password, User& out_user);
    bool user_exists(const std::string& username) const;
    
    std::vector<User> get_all_users() const;
    
private:
    void load_users();
    void save_users();
    
    std::string db_filepath_;
    std::unordered_map<std::string, User> users_;
};

} // namespace nexus_os::users

#endif // NEXUS_OS_USER_MANAGER_HPP

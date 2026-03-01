#include "nexus_os/users/user_manager.hpp"
#include "nexus_os/utils/helpers.hpp"
#include "nexus_os/core/logger.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>

namespace nexus_os::users {

UserManager::UserManager() {}

void UserManager::init(const std::string& filepath) {
    db_filepath_ = filepath;
    load_users();
    
    // Create default admin user if none exist
    if (users_.empty()) {
        core::Logger::get_instance().log(core::LogSeverity::INFO, "UserManager", "No users database found. Initializing default admin user.");
        create_user("admin", "admin", core::UserRole::ADMIN);
        create_user("user", "password", core::UserRole::USER);
        create_user("guest", "guest", core::UserRole::GUEST);
    }
}

bool UserManager::create_user(const std::string& username, const std::string& password, core::UserRole role) {
    if (username.empty() || password.empty()) return false;
    if (users_.find(username) != users_.end()) return false;
    
    std::string pw_hash = utils::helpers::hash_sha256_mock(password);
    users_[username] = User{username, pw_hash, role};
    save_users();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "UserManager", "User created: " + username + " (" + core::to_string(role) + ")");
    return true;
}

bool UserManager::delete_user(const std::string& username) {
    if (username == "admin") {
        core::Logger::get_instance().log(core::LogSeverity::WARNING, "UserManager", "Attempt to delete protected admin account failed");
        return false; // Admin cannot be deleted
    }
    
    auto it = users_.find(username);
    if (it == users_.end()) return false;
    
    users_.erase(it);
    save_users();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "UserManager", "User deleted: " + username);
    return true;
}

bool UserManager::change_password(const std::string& username, const std::string& old_pw, const std::string& new_pw) {
    auto it = users_.find(username);
    if (it == users_.end()) return false;
    
    std::string old_hash = utils::helpers::hash_sha256_mock(old_pw);
    if (it->second.password_hash != old_hash) return false;
    
    it->second.password_hash = utils::helpers::hash_sha256_mock(new_pw);
    save_users();
    
    core::Logger::get_instance().log(core::LogSeverity::INFO, "UserManager", "Password changed for: " + username);
    return true;
}

bool UserManager::authenticate(const std::string& username, const std::string& password, User& out_user) {
    auto it = users_.find(username);
    if (it == users_.end()) return false;
    
    std::string test_hash = utils::helpers::hash_sha256_mock(password);
    if (it->second.password_hash == test_hash) {
        out_user = it->second;
        return true;
    }
    return false;
}

bool UserManager::user_exists(const std::string& username) const {
    return users_.find(username) != users_.end();
}

std::vector<User> UserManager::get_all_users() const {
    std::vector<User> list;
    for (const auto& [_, u] : users_) {
        list.push_back(u);
    }
    return list;
}

void UserManager::load_users() {
    std::ifstream file(db_filepath_, std::ios::binary);
    if (!file.is_open()) return;
    
    users_.clear();
    
    while (file.peek() != EOF) {
        User u;
        
        // Read username
        uint32_t name_len = 0;
        file.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));
        if (file.gcount() != sizeof(name_len)) break;
        u.username.resize(name_len);
        file.read(&u.username[0], name_len);
        
        // Read password hash
        uint32_t pw_len = 0;
        file.read(reinterpret_cast<char*>(&pw_len), sizeof(pw_len));
        u.password_hash.resize(pw_len);
        file.read(&u.password_hash[0], pw_len);
        
        // Read role
        uint32_t role_val = 0;
        file.read(reinterpret_cast<char*>(&role_val), sizeof(role_val));
        u.role = static_cast<core::UserRole>(role_val);
        
        users_[u.username] = u;
    }
    file.close();
}

void UserManager::save_users() {
    std::filesystem::path path(db_filepath_);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    
    std::ofstream file(db_filepath_, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return;
    
    for (const auto& [_, u] : users_) {
        uint32_t name_len = static_cast<uint32_t>(u.username.length());
        file.write(reinterpret_cast<const char*>(&name_len), sizeof(name_len));
        file.write(u.username.data(), name_len);
        
        uint32_t pw_len = static_cast<uint32_t>(u.password_hash.length());
        file.write(reinterpret_cast<const char*>(&pw_len), sizeof(pw_len));
        file.write(u.password_hash.data(), pw_len);
        
        uint32_t role_val = static_cast<uint32_t>(u.role);
        file.write(reinterpret_cast<const char*>(&role_val), sizeof(role_val));
    }
    file.close();
}

} // namespace nexus_os::users

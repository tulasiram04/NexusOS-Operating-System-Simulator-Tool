#include "nexus_os/core/logger.hpp"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <chrono>

namespace nexus_os::core {

Logger& Logger::get_instance() {
    static Logger instance;
    return instance;
}

Logger::~Logger() {
    shutdown();
}

void Logger::init(const std::string& filepath) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (running_) return;
    
    log_filepath_ = filepath;
    
    // Ensure directories exist
    std::filesystem::path path(filepath);
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    
    running_ = true;
    worker_thread_ = std::thread(&Logger::worker_loop, this);
}

void Logger::shutdown() {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (!running_) return;
        running_ = false;
    }
    cv_.notify_all();
    
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

void Logger::log(LogSeverity severity, const std::string& module, const std::string& msg) {
    int64_t now_epoch = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    
    LogEntry entry{now_epoch, severity, module, msg};
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (!running_) return;
        log_queue_.push(entry);
        recent_logs_.push_back(entry);
        if (recent_logs_.size() > 100) {
            recent_logs_.erase(recent_logs_.begin());
        }
    }
    cv_.notify_one();
}

void Logger::worker_loop() {
    while (true) {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        cv_.wait(lock, [this]() { return !log_queue_.empty() || !running_; });
        
        if (log_queue_.empty() && !running_) {
            break;
        }
        
        // Drain local batch of logs to avoid writing to file byte-by-byte inside lock
        std::vector<LogEntry> batch;
        while (!log_queue_.empty()) {
            batch.push_back(log_queue_.front());
            log_queue_.pop();
        }
        lock.unlock(); // Unlock queue so log callers aren't blocked during I/O
        
        std::ofstream file(log_filepath_, std::ios::binary | std::ios::app);
        if (file.is_open()) {
            for (const auto& entry : batch) {
                // Write timestamp (int64_t)
                file.write(reinterpret_cast<const char*>(&entry.timestamp), sizeof(entry.timestamp));
                
                // Write severity (uint32_t)
                uint32_t sev = static_cast<uint32_t>(entry.severity);
                file.write(reinterpret_cast<const char*>(&sev), sizeof(sev));
                
                // Write module length & string
                uint32_t mod_len = static_cast<uint32_t>(entry.module.length());
                file.write(reinterpret_cast<const char*>(&mod_len), sizeof(mod_len));
                file.write(entry.module.data(), mod_len);
                
                // Write message length & string
                uint32_t msg_len = static_cast<uint32_t>(entry.message.length());
                file.write(reinterpret_cast<const char*>(&msg_len), sizeof(msg_len));
                file.write(entry.message.data(), msg_len);
            }
            file.close();
        }
    }
}

std::vector<LogEntry> Logger::read_logs() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    std::vector<LogEntry> logs;
    
    std::ifstream file(log_filepath_, std::ios::binary);
    if (!file.is_open()) {
        return logs;
    }
    
    while (file.peek() != EOF) {
        LogEntry entry;
        
        // Read timestamp
        file.read(reinterpret_cast<char*>(&entry.timestamp), sizeof(entry.timestamp));
        if (file.gcount() != sizeof(entry.timestamp)) break;
        
        // Read severity
        uint32_t sev = 0;
        file.read(reinterpret_cast<char*>(&sev), sizeof(sev));
        entry.severity = static_cast<LogSeverity>(sev);
        
        // Read module
        uint32_t mod_len = 0;
        file.read(reinterpret_cast<char*>(&mod_len), sizeof(mod_len));
        entry.module.resize(mod_len);
        file.read(&entry.module[0], mod_len);
        
        // Read message
        uint32_t msg_len = 0;
        file.read(reinterpret_cast<char*>(&msg_len), sizeof(msg_len));
        entry.message.resize(msg_len);
        file.read(&entry.message[0], msg_len);
        
        logs.push_back(entry);
    }
    
    file.close();
    return logs;
}

void Logger::clear_logs() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    recent_logs_.clear();
    std::ofstream file(log_filepath_, std::ios::binary | std::ios::trunc);
    if (file.is_open()) {
        file.close();
    }
}

std::vector<LogEntry> Logger::get_recent_logs(size_t max_count) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    size_t to_copy = std::min(max_count, recent_logs_.size());
    if (to_copy == 0) return {};
    return std::vector<LogEntry>(recent_logs_.end() - to_copy, recent_logs_.end());
}

} // namespace nexus_os::core

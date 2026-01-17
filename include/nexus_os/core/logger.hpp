#ifndef NEXUS_OS_LOGGER_HPP
#define NEXUS_OS_LOGGER_HPP

#include <string>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <thread>
#include <cstdint>
#include "nexus_os/core/types.hpp"

namespace nexus_os::core {

struct LogEntry {
    int64_t timestamp;
    LogSeverity severity;
    std::string module;
    std::string message;
};

class Logger {
public:
    static Logger& get_instance();
    
    void init(const std::string& filepath);
    void shutdown();
    
    void log(LogSeverity severity, const std::string& module, const std::string& msg);
    
    std::vector<LogEntry> read_logs();
    void clear_logs();
    std::vector<LogEntry> get_recent_logs(size_t max_count);
    
private:
    Logger() = default;
    ~Logger();
    
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    
    void worker_loop();
    
    std::string log_filepath_;
    std::queue<LogEntry> log_queue_;
    std::mutex queue_mutex_;
    std::condition_variable cv_;
    std::thread worker_thread_;
    bool running_ = false;
    std::vector<LogEntry> recent_logs_;
};

} // namespace nexus_os::core

#endif // NEXUS_OS_LOGGER_HPP

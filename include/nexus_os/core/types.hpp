#ifndef NEXUS_OS_TYPES_HPP
#define NEXUS_OS_TYPES_HPP

#include <string>

namespace nexus_os::core {

enum class ProcessState {
    READY,
    RUNNING,
    WAITING,
    BLOCKED,
    TERMINATED
};

inline std::string to_string(ProcessState state) {
    switch (state) {
        case ProcessState::READY: return "READY";
        case ProcessState::RUNNING: return "RUNNING";
        case ProcessState::WAITING: return "WAITING";
        case ProcessState::BLOCKED: return "BLOCKED";
        case ProcessState::TERMINATED: return "TERMINATED";
    }
    return "UNKNOWN";
}

enum class LogSeverity {
    INFO,
    WARNING,
    ERR, // Named ERR to avoid clashes with win32 ERROR macro
    CRITICAL
};

inline std::string to_string(LogSeverity severity) {
    switch (severity) {
        case LogSeverity::INFO: return "INFO";
        case LogSeverity::WARNING: return "WARNING";
        case LogSeverity::ERR: return "ERROR";
        case LogSeverity::CRITICAL: return "CRITICAL";
    }
    return "UNKNOWN";
}

enum class UserRole {
    ADMIN,
    USER,
    GUEST
};

inline std::string to_string(UserRole role) {
    switch (role) {
        case UserRole::ADMIN: return "ADMIN";
        case UserRole::USER: return "USER";
        case UserRole::GUEST: return "GUEST";
    }
    return "UNKNOWN";
}

enum class SchedulingAlgorithm {
    FCFS,
    SJF,
    ROUND_ROBIN,
    PRIORITY,
    MLQ,
    MLFQ
};

inline std::string to_string(SchedulingAlgorithm algo) {
    switch (algo) {
        case SchedulingAlgorithm::FCFS: return "FCFS";
        case SchedulingAlgorithm::SJF: return "SJF";
        case SchedulingAlgorithm::ROUND_ROBIN: return "Round Robin";
        case SchedulingAlgorithm::PRIORITY: return "Priority";
        case SchedulingAlgorithm::MLQ: return "Multilevel Queue";
        case SchedulingAlgorithm::MLFQ: return "Multilevel Feedback Queue";
    }
    return "UNKNOWN";
}

enum class MemoryAllocationPolicy {
    FIRST_FIT,
    BEST_FIT,
    WORST_FIT,
    BUDDY
};

inline std::string to_string(MemoryAllocationPolicy policy) {
    switch (policy) {
        case MemoryAllocationPolicy::FIRST_FIT: return "First Fit";
        case MemoryAllocationPolicy::BEST_FIT: return "Best Fit";
        case MemoryAllocationPolicy::WORST_FIT: return "Worst Fit";
        case MemoryAllocationPolicy::BUDDY: return "Buddy Allocation";
    }
    return "UNKNOWN";
}

enum class PageReplacementAlgorithm {
    FIFO,
    LRU,
    OPTIMAL
};

inline std::string to_string(PageReplacementAlgorithm algo) {
    switch (algo) {
        case PageReplacementAlgorithm::FIFO: return "FIFO";
        case PageReplacementAlgorithm::LRU: return "LRU";
        case PageReplacementAlgorithm::OPTIMAL: return "Optimal";
    }
    return "UNKNOWN";
}

} // namespace nexus_os::core

#endif // NEXUS_OS_TYPES_HPP

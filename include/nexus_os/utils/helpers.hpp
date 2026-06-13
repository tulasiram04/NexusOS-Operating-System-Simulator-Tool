#ifndef NEXUS_OS_HELPERS_HPP
#define NEXUS_OS_HELPERS_HPP

#include <string>
#include <vector>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <cstdint>

namespace nexus_os::utils::helpers {

inline std::string trim(const std::string& str) {
    auto start = std::find_if_not(str.begin(), str.end(), [](unsigned char ch) {
        return std::isspace(ch);
    });
    auto end = std::find_if_not(str.rbegin(), str.rend(), [](unsigned char ch) {
        return std::isspace(ch);
    }).base();
    return (start < end ? std::string(start, end) : "");
}

inline std::vector<std::string> split(const std::string& s, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

inline std::string get_current_time_str() {
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

inline std::string get_current_time_only_str() {
    auto now = std::chrono::system_clock::now();
    auto in_time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&in_time_t), "%H:%M:%S");
    return ss.str();
}

// FNV-1a Hashing simulation (returns a 64-bit hex hash string)
inline std::string hash_sha256_mock(const std::string& value, const std::string& salt = "NexusOS_Salt_998") {
    std::string combined = value + salt;
    uint64_t hash = 14695981039346656037ULL; // FNV offset basis
    const uint64_t prime = 1099511628211ULL; // FNV prime
    
    for (char c : combined) {
        hash ^= static_cast<uint64_t>(c);
        hash *= prime;
    }
    
    std::stringstream ss;
    ss << std::hex << std::setw(16) << std::setfill('0') << hash;
    return ss.str();
}

inline std::string draw_progress_bar(double percentage, int width = 30, const std::string& color = "") {
    if (percentage < 0.0) percentage = 0.0;
    if (percentage > 100.0) percentage = 100.0;
    
    int pos = static_cast<int>(width * (percentage / 100.0));
    std::stringstream ss;
    
    if (!color.empty()) {
        ss << color;
    }
    ss << "[";
    for (int i = 0; i < width; ++i) {
        if (i < pos) ss << "=";
        else if (i == pos) ss << ">";
        else ss << " ";
    }
    ss << "] " << std::fixed << std::setprecision(1) << percentage << "%";
    if (!color.empty()) {
        ss << "\033[0m"; // Reset color
    }
    return ss.str();
}

inline int get_visual_length(const std::string& str) {
    int length = 0;
    bool in_ansi = false;
    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '\033') {
            in_ansi = true;
        } else if (in_ansi && str[i] == 'm') {
            in_ansi = false;
        } else if (!in_ansi) {
            unsigned char c = static_cast<unsigned char>(str[i]);
            if (c < 0x80 || c >= 0xC0) {
                length++;
            }
        }
    }
    return length;
}

inline std::string truncate_visual(const std::string& str, int max_len) {
    std::string result = "";
    int current_len = 0;
    bool in_ansi = false;
    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '\033') {
            in_ansi = true;
            result += str[i];
        } else if (in_ansi && str[i] == 'm') {
            in_ansi = false;
            result += str[i];
        } else if (in_ansi) {
            result += str[i];
        } else {
            unsigned char c = static_cast<unsigned char>(str[i]);
            bool is_lead_or_ascii = (c < 0x80 || c >= 0xC0);
            if (is_lead_or_ascii) {
                if (current_len >= max_len) {
                    break;
                }
                current_len++;
            }
            result += str[i];
        }
    }
    result += "\033[0m";
    return result;
}

inline std::string make_table_row(const std::vector<std::string>& columns, const std::vector<int>& widths) {
    std::stringstream ss;
    ss << "|";
    for (size_t i = 0; i < columns.size(); ++i) {
        std::string col = columns[i];
        int w = widths[i];
        if (static_cast<int>(col.length()) > w - 2) {
            col = col.substr(0, w - 5) + "...";
        }
        ss << " " << std::left << std::setw(w - 2) << col << " |";
    }
    ss << "\n";
    return ss.str();
}

inline std::string make_table_separator(const std::vector<int>& widths) {
    std::stringstream ss;
    ss << "+";
    for (int w : widths) {
        ss << std::string(w - 1, '-') << "+";
    }
    ss << "\n";
    return ss.str();
}

} // namespace nexus_os::utils::helpers

#endif // NEXUS_OS_HELPERS_HPP

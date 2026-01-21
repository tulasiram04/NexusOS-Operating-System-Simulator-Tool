#include "nexus_os/core/boot.hpp"
#include "nexus_os/utils/ansi_colors.hpp"
#include "nexus_os/utils/helpers.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>

namespace nexus_os::core {

BootManager::BootManager() {}

void BootManager::render_boot_screen() {
    std::cout << "\033[?25l"; // Hide cursor
    std::cout << utils::ansi::CLEAR_SCREEN;
    
    std::string spaces(20, ' ');
    std::cout << "\n\n\n\n\n"; // Vertical offset
    
    // Windows Console Color Codes (using ANSI mappings)
    std::string blue = "\033[34m";    // Blue Headers
    std::string green = "\033[32m";   // Green Success
    std::string yellow = "\033[33m";  // Yellow Warning
    std::string red = "\033[31m";     // Errors
    std::string white = "\033[37m";   // White Normal Text
    std::string reset = "\033[0m";
    
    std::string line_78 = "";
    for (int i = 0; i < 78; ++i) line_78 += "─";
    
    std::cout << spaces << blue << "┌" << line_78 << "┐" << reset << "\n";
    std::cout << spaces << blue << "│" << reset << "                         " << blue << "NEXUSOS BIOS v3.0 - BOOT SEQUENCE" << reset << "                         " << blue << "│" << reset << "\n";
    std::cout << spaces << blue << "├" << line_78 << "┤" << reset << "\n";
    
    auto animate_step = [&](const std::string& label) {
        for (int pct = 0; pct <= 100; pct += 10) {
            std::cout << "\r" << spaces << blue << "│ " << reset << std::left << std::setw(28) << label << " ";
            
            int filled = pct / 10;
            std::cout << "[";
            std::cout << green;
            for (int i = 0; i < filled; ++i) std::cout << "█";
            std::cout << reset;
            for (int i = filled; i < 10; ++i) std::cout << "░";
            std::cout << "] " << std::right << std::setw(3) << pct << "%";
            
            std::cout << std::string(25, ' ') << blue << " │" << reset << std::flush;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::cout << "\n";
    };
    
    std::cout << spaces << blue << "│" << std::string(78, ' ') << "│" << reset << "\n";
    
    animate_step("Initializing Kernel");
    animate_step("Loading Memory Manager");
    animate_step("Loading Scheduler");
    animate_step("Loading File System");
    animate_step("Loading Security");
    animate_step("Loading Logger");
    animate_step("Loading Monitor");
    
    std::cout << spaces << blue << "│" << std::string(78, ' ') << "│" << reset << "\n";
    std::cout << spaces << blue << "├" << line_78 << "┤" << reset << "\n";
    
    // System Ready Success Line
    std::cout << spaces << blue << "│ " << green << "SYSTEM READY. Starting NexusOS Control Center..." << std::string(30, ' ') << blue << "│" << reset << "\n";
    std::cout << spaces << blue << "└" << line_78 << "┘" << reset << "\n";
    
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    std::cout << "\033[?25h"; // Show cursor
    std::cout << utils::ansi::CLEAR_SCREEN;
}

} // namespace nexus_os::core

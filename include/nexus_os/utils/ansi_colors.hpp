#ifndef NEXUS_OS_ANSI_COLORS_HPP
#define NEXUS_OS_ANSI_COLORS_HPP

#include <string>

namespace nexus_os::utils::ansi {

// Standard Control Codes
inline const std::string RESET         = "\033[0m";
inline const std::string BOLD          = "\033[1m";
inline const std::string DIM           = "\033[2m";
inline const std::string ITALIC        = "\033[3m";
inline const std::string UNDERLINE     = "\033[4m";
inline const std::string REVERSE       = "\033[7m";

// Standard 16-color Foreground
inline const std::string BLACK         = "\033[30m";
inline const std::string RED           = "\033[31m";
inline const std::string GREEN         = "\033[32m";
inline const std::string YELLOW        = "\033[33m";
inline const std::string BLUE          = "\033[34m";
inline const std::string MAGENTA       = "\033[35m";
inline const std::string CYAN          = "\033[36m";
inline const std::string WHITE         = "\033[37m";

inline const std::string BRIGHT_BLACK   = "\033[90m";
inline const std::string BRIGHT_RED     = "\033[91m";
inline const std::string BRIGHT_GREEN   = "\033[92m";
inline const std::string BRIGHT_YELLOW  = "\033[93m";
inline const std::string BRIGHT_BLUE    = "\033[94m";
inline const std::string BRIGHT_MAGENTA = "\033[95m";
inline const std::string BRIGHT_CYAN    = "\033[96m";
inline const std::string BRIGHT_WHITE   = "\033[97m";

// Premium 24-bit Truecolor Foreground Palette
inline const std::string SAPPHIRE      = "\033[38;2;52;152;219m";
inline const std::string EMERALD       = "\033[38;2;46;204;113m";
inline const std::string AMETHYST      = "\033[38;2;155;89;182m";
inline const std::string GOLDEN        = "\033[38;2;241;196;15m";
inline const std::string CORAL         = "\033[38;2;231;76;60m";
inline const std::string TEAL          = "\033[38;2;0;168;204m";
inline const std::string CHARCOAL      = "\033[38;2;44;62;80m";
inline const std::string MINT          = "\033[38;2;26;188;156m";
inline const std::string ORANGE        = "\033[38;2;230;126;34m";
inline const std::string CLOUD         = "\033[38;2;236;240;241m";

// 24-bit Truecolor Background Palette
inline const std::string BG_DARK       = "\033[48;2;30;30;30m";
inline const std::string BG_SAPPHIRE   = "\033[48;2;41;128;185m";
inline const std::string BG_EMERALD    = "\033[48;2;39;174;96m";
inline const std::string BG_CORAL      = "\033[48;2;192;57;43m";
inline const std::string BG_CHARCOAL   = "\033[48;2;44;62;80m";

// Cursor Control
inline const std::string CLEAR_SCREEN  = "\033[2J\033[H";
inline const std::string CURSOR_HOME   = "\033[H";
inline const std::string HIDE_CURSOR   = "\033[?25l";
inline const std::string SHOW_CURSOR   = "\033[?25h";

} // namespace nexus_os::utils::ansi

#endif // NEXUS_OS_ANSI_COLORS_HPP

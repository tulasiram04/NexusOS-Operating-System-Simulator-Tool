#include "nexus_os/ui/theme_manager.hpp"
#include "nexus_os/utils/ansi_colors.hpp"

namespace nexus_os::ui {

ThemeManager& ThemeManager::get_instance() {
    static ThemeManager instance;
    return instance;
}

ThemeManager::ThemeManager() : current_theme_name_("classic") {
    // Populate default engineering theme presets
    themes_["classic"] = {
        "classic",
        utils::ansi::SAPPHIRE,           // Header Border (Blue)
        utils::ansi::SAPPHIRE,           // Panel Border
        utils::ansi::RESET,              // Normal text (White)
        utils::ansi::SAPPHIRE,           // Accent text (Blue)
        utils::ansi::EMERALD,            // Success (Green)
        utils::ansi::GOLDEN,             // Warning (Yellow)
        utils::ansi::CORAL,              // Danger (Red)
        utils::ansi::AMETHYST            // Highlight
    };
    
    themes_["dark"] = {
        "dark",
        "\033[90m",                      // Dark Grey
        "\033[90m",
        "\033[37m",                      // Off-white
        "\033[97m",
        "\033[32m",                      // Green
        "\033[33m",                      // Yellow
        "\033[31m",                      // Red
        "\033[36m"                       // Cyan
    };
    
    themes_["matrix"] = {
        "matrix",
        "\033[32m",                      // Dark Green
        "\033[32m",
        "\033[32m",                      // Green text
        "\033[92m\033[1m",               // Bright Green bold
        "\033[92m",
        "\033[32m",
        "\033[31m",
        "\033[92m"
    };

    themes_["cyberpunk"] = {
        "cyberpunk",
        "\033[95m",                      // Magenta
        "\033[95m",
        "\033[96m",                      // Cyan Text
        "\033[93m",                      // Yellow Accents
        "\033[92m",                      // Green
        "\033[93m",
        "\033[91m",
        "\033[95m"
    };
}

void ThemeManager::set_theme(const std::string& name) {
    if (themes_.find(name) != themes_.end()) {
        current_theme_name_ = name;
    }
}

Theme ThemeManager::get_current_theme() const {
    auto it = themes_.find(current_theme_name_);
    if (it != themes_.end()) {
        return it->second;
    }
    return themes_.at("classic");
}

std::vector<std::string> ThemeManager::get_available_themes() const {
    std::vector<std::string> names;
    for (const auto& [name, _] : themes_) {
        names.push_back(name);
    }
    return names;
}

} // namespace nexus_os::ui

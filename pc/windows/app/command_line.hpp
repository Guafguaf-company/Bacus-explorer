#pragma once

#include <string>
#include <vector>

namespace bacus::app {

struct CommandLine {
    std::string program;

    std::vector<std::string> original_arguments;
    std::vector<std::string> application_arguments;
    std::vector<std::string> chromium_arguments;
    std::vector<std::string> gtk_arguments;

    bool show_help = false;
    bool show_version = false;
    bool open_homepage = false;

    std::vector<std::string> unknown_arguments;
};

CommandLine parse_command_line();

} // namespace bacus::app

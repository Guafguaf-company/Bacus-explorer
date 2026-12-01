#include "command_line.hpp"

#include <windows.h>
#include <shellapi.h>

namespace bacus::app {

namespace {

bool starts_with(
    const std::string& value,
    const std::string& prefix
) {
    return value.compare(0, prefix.size(), prefix) == 0;
}

std::string to_utf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size <= 1) {
        return {};
    }

    std::string result(
        static_cast<size_t>(size - 1),
        '\0'
    );

    WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        result.data(),
        size,
        nullptr,
        nullptr
    );

    return result;
}

} // namespace

CommandLine parse_command_line() {
    CommandLine result;

    int argc = 0;

    LPWSTR* argv = CommandLineToArgvW(
        GetCommandLineW(),
        &argc
    );

    if (!argv || argc <= 0) {
        return result;
    }

    result.program = to_utf8(argv[0]);

    bool application_arguments_finished = false;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = to_utf8(argv[i]);

        result.original_arguments.push_back(argument);

        if (!application_arguments_finished &&
            argument == "--") {

            application_arguments_finished = true;
            result.application_arguments.push_back(argument);
            continue;
        }

        if (!application_arguments_finished &&
            starts_with(argument, "--bacus-")) {

            result.application_arguments.push_back(argument);

            if (argument == "--bacus-ayuda") {
                result.show_help = true;
            } else if (argument == "--bacus-version") {
                result.show_version = true;
            } else if (argument == "--bacus-inicio") {
                result.open_homepage = true;
            }

            continue;
        }

        if (!application_arguments_finished &&
            starts_with(argument, "--gtk-")) {

            result.gtk_arguments.push_back(argument);
            continue;
        }

        result.chromium_arguments.push_back(argument);
    }

    LocalFree(argv);

    return result;
}

} // namespace bacus::app

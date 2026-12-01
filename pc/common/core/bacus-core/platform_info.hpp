#pragma once

#include <string_view>

namespace bacus::core::platform {

enum class OperatingSystem {
    Windows,
    Linux,
    macOS,
    BSD,
    Unknown
};

constexpr OperatingSystem current_os() noexcept {
#if defined(_WIN32)
    return OperatingSystem::Windows;
#elif defined(__APPLE__)
    return OperatingSystem::macOS;
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || \
      defined(__NetBSD__) || defined(__DragonFly__)
    return OperatingSystem::BSD;
#elif defined(__linux__)
    return OperatingSystem::Linux;
#else
    return OperatingSystem::Unknown;
#endif
}

constexpr std::string_view os_name() noexcept {
    switch (current_os()) {
        case OperatingSystem::Windows: return "Windows";
        case OperatingSystem::Linux:   return "Linux";
        case OperatingSystem::macOS:   return "macOS";
        case OperatingSystem::BSD:     return "BSD";
        default:                       return "Unknown";
    }
}

constexpr bool is_windows() noexcept {
    return current_os() == OperatingSystem::Windows;
}

constexpr bool is_unix() noexcept {
    return current_os() != OperatingSystem::Windows &&
           current_os() != OperatingSystem::Unknown;
}

}

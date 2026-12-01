#include "platform_paths.hpp"

#include <cstdlib>
#include <string>

#ifdef _WIN32
    #define NOMINMAX
    #include <windows.h>
    #include <shlobj.h>
#endif

namespace bacus::core::platform {

namespace {

std::filesystem::path environment_path(
    const char* variable,
    const std::filesystem::path& fallback
) {
    const char* value = std::getenv(variable);

    if (value && *value) {
        return std::filesystem::path(value);
    }

    return fallback;
}

#ifdef _WIN32

std::filesystem::path known_folder(REFKNOWNFOLDERID folder) {
    PWSTR path = nullptr;

    if (FAILED(SHGetKnownFolderPath(
            folder, KF_FLAG_CREATE, nullptr, &path))) {
        return {};
    }

    std::filesystem::path result(path);
    CoTaskMemFree(path);

    return result;
}

#endif

}

std::filesystem::path config_directory() {
#ifdef _WIN32
    return known_folder(FOLDERID_RoamingAppData)
        / "BacusExplorer";
#else
    return environment_path(
        "XDG_CONFIG_HOME",
        environment_path("HOME", ".") / ".config"
    ) / "bacus-explorer";
#endif
}

std::filesystem::path data_directory() {
#ifdef _WIN32
    return known_folder(FOLDERID_LocalAppData)
        / "BacusExplorer";
#else
    return environment_path(
        "XDG_DATA_HOME",
        environment_path("HOME", ".") / ".local/share"
    ) / "bacus-explorer";
#endif
}

std::filesystem::path cache_directory() {
#ifdef _WIN32
    return known_folder(FOLDERID_LocalAppData)
        / "BacusExplorer" / "Cache";
#else
    return environment_path(
        "XDG_CACHE_HOME",
        environment_path("HOME", ".") / ".cache"
    ) / "bacus-explorer";
#endif
}

std::filesystem::path downloads_directory() {
#ifdef _WIN32
    return known_folder(FOLDERID_Downloads);
#else
    return environment_path(
        "XDG_DOWNLOAD_DIR",
        environment_path("HOME", ".") / "Downloads"
    );
#endif
}

}

#define UNICODE
#define _UNICODE

#include "preferences.hpp"

#include <windows.h>
#include <shlobj.h>

#include <filesystem>
#include <string>
#include <vector>

namespace bacus::app {

namespace {

std::wstring to_wide(const std::string& value)
{
    if (value.empty()) {
        return {};
    }

    const int required = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        nullptr,
        0
    );

    if (required <= 0) {
        return {};
    }

    std::wstring result(
        static_cast<std::size_t>(required),
        L'\0'
    );

    const int converted = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        result.data(),
        required
    );

    if (converted <= 0) {
        return {};
    }

    result.resize(static_cast<std::size_t>(converted - 1));
    return result;
}

std::string to_utf8(const std::wstring& value)
{
    if (value.empty()) {
        return {};
    }

    const int required = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (required <= 0) {
        return {};
    }

    std::string result(
        static_cast<std::size_t>(required),
        '\0'
    );

    const int converted = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        result.data(),
        required,
        nullptr,
        nullptr
    );

    if (converted <= 0) {
        return {};
    }

    result.resize(static_cast<std::size_t>(converted - 1));
    return result;
}

bool ensure_preferences_directory()
{
    const std::wstring path = preferences_file_path();

    if (path.empty()) {
        return false;
    }

    const std::filesystem::path directory =
        std::filesystem::path(path).parent_path();

    std::error_code error;

    std::filesystem::create_directories(
        directory,
        error
    );

    return !error &&
           std::filesystem::exists(directory);
}

} // namespace

std::wstring preferences_file_path()
{
    PWSTR app_data = nullptr;

    const HRESULT result = SHGetKnownFolderPath(
        FOLDERID_RoamingAppData,
        KF_FLAG_CREATE,
        nullptr,
        &app_data
    );

    if (FAILED(result) || app_data == nullptr) {
        return {};
    }

    std::filesystem::path path(app_data);
    CoTaskMemFree(app_data);

    path /= L"Bacus Explorer";
    path /= L"preferences.ini";

    return path.wstring();
}

std::string get_preference(
    const char* group,
    const char* key,
    const char* fallback
)
{
    if (!group || !key) {
        return fallback ? fallback : "";
    }

    const std::wstring file = preferences_file_path();
    const std::wstring wide_group = to_wide(group);
    const std::wstring wide_key = to_wide(key);
    const std::wstring wide_fallback =
        to_wide(fallback ? fallback : "");

    if (file.empty() ||
        wide_group.empty() ||
        wide_key.empty()) {
        return fallback ? fallback : "";
    }

    std::vector<wchar_t> buffer(32768, L'\0');

    const DWORD length = GetPrivateProfileStringW(
        wide_group.c_str(),
        wide_key.c_str(),
        wide_fallback.c_str(),
        buffer.data(),
        static_cast<DWORD>(buffer.size()),
        file.c_str()
    );

    return to_utf8(
        std::wstring(buffer.data(), length)
    );
}

bool get_boolean_preference(
    const char* group,
    const char* key,
    bool fallback
)
{
    if (!group || !key) {
        return fallback;
    }

    const std::wstring file = preferences_file_path();
    const std::wstring wide_group = to_wide(group);
    const std::wstring wide_key = to_wide(key);

    if (file.empty() ||
        wide_group.empty() ||
        wide_key.empty()) {
        return fallback;
    }

    const UINT default_value = fallback ? 1u : 0u;

    const UINT value = GetPrivateProfileIntW(
        wide_group.c_str(),
        wide_key.c_str(),
        default_value,
        file.c_str()
    );

    return value != 0;
}

bool set_preference(
    const char* group,
    const char* key,
    const std::string& value
)
{
    if (!group || !key || !ensure_preferences_directory()) {
        return false;
    }

    const std::wstring wide_group = to_wide(group);
    const std::wstring wide_key = to_wide(key);
    const std::wstring wide_value = to_wide(value);
    const std::wstring file = preferences_file_path();

    if (wide_group.empty() ||
        wide_key.empty() ||
        file.empty()) {
        return false;
    }

    return WritePrivateProfileStringW(
        wide_group.c_str(),
        wide_key.c_str(),
        wide_value.c_str(),
        file.c_str()
    ) != FALSE;
}

bool set_boolean_preference(
    const char* group,
    const char* key,
    bool value
)
{
    return set_preference(
        group,
        key,
        value ? "1" : "0"
    );
}

} // namespace bacus::app

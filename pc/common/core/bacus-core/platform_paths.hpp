#pragma once

#include <filesystem>

namespace bacus::core::platform {

std::filesystem::path config_directory();
std::filesystem::path data_directory();
std::filesystem::path cache_directory();
std::filesystem::path downloads_directory();

}

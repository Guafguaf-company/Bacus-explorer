#pragma once

#include <string>

namespace bacus::core {

bool is_internal_url(const std::string& url);
bool has_url_scheme(const std::string& value);
std::string trim_address(const std::string& value);
std::string normalize_internal_url(const std::string& value);

}

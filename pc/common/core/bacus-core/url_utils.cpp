#include "url_utils.hpp"

#include <algorithm>
#include <cctype>

namespace bacus::core {

std::string trim_address(const std::string& value) {
    const auto first = std::find_if_not(
        value.begin(),
        value.end(),
        [](unsigned char c) {
            return std::isspace(c);
        }
    );

    const auto last = std::find_if_not(
        value.rbegin(),
        value.rend(),
        [](unsigned char c) {
            return std::isspace(c);
        }
    ).base();

    if (first >= last) {
        return {};
    }

    return std::string(first, last);
}

bool is_internal_url(const std::string& url) {
    return url.rfind("about:", 0) == 0 ||
           url.rfind("bacus:", 0) == 0;
}

bool has_url_scheme(const std::string& value) {
    const auto separator = value.find(':');

    if (separator == std::string::npos || separator == 0) {
        return false;
    }

    if (!std::isalpha(
            static_cast<unsigned char>(value[0]))) {
        return false;
    }

    for (std::size_t i = 1; i < separator; ++i) {
        const unsigned char c =
            static_cast<unsigned char>(value[i]);

        if (!std::isalnum(c) &&
            c != '+' && c != '-' && c != '.') {
            return false;
        }
    }

    return true;
}

std::string normalize_internal_url(const std::string& input) {
    std::string value = trim_address(input);

    if (value.empty()) {
        return "about:newtab";
    }

    if (value == "about:home") {
        return "about:newtab";
    }

    return value;
}

}

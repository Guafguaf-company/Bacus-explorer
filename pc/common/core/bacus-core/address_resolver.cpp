#include "address_resolver.hpp"
#include "url_utils.hpp"

namespace bacus::core {

namespace {

std::string search_prefix(SearchEngine engine) {
    switch (engine) {
        case SearchEngine::DuckDuckGo:
            return "https://duckduckgo.com/?q=";

        case SearchEngine::Bing:
            return "https://www.bing.com/search?q=";

        case SearchEngine::Wikipedia:
            return "https://es.wikipedia.org/w/index.php?search=";

        case SearchEngine::Google:
        default:
            return "https://www.google.com/search?q=";
    }
}

bool is_localhost(const std::string& value) {
    return value == "localhost" ||
           value.rfind("localhost:", 0) == 0 ||
           value.rfind("localhost/", 0) == 0;
}

bool looks_like_domain(const std::string& value) {
    return value.find('.') != std::string::npos ||
           value.rfind("[", 0) == 0;
}

}

std::string encode_url_component(const std::string& input) {
    constexpr char HEX[] = "0123456789ABCDEF";

    std::string result;

    for (unsigned char c : input) {
        const bool safe =
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' ||
            c == '.' || c == '~';

        if (safe) {
            result += static_cast<char>(c);
        } else {
            result += '%';
            result += HEX[c >> 4];
            result += HEX[c & 0x0F];
        }
    }

    return result;
}

AddressResult resolve_address(
    const std::string& input,
    SearchEngine engine
) {
    const std::string value =
        normalize_internal_url(input);

    if (value.empty() || value == "about:newtab") {
        return {"about:newtab", false, true};
    }

    if (is_internal_url(value)) {
        return {value, false, true};
    }

    if (has_url_scheme(value)) {
        return {value, false, false};
    }

    if (is_localhost(value)) {
        return {"http://" + value, false, false};
    }

    if (value.find_first_of(" \t\r\n") != std::string::npos) {
        return {
            search_prefix(engine) + encode_url_component(value),
            true,
            false
        };
    }

    if (looks_like_domain(value)) {
        return {"https://" + value, false, false};
    }

    return {
        search_prefix(engine) + encode_url_component(value),
        true,
        false
    };
}

}

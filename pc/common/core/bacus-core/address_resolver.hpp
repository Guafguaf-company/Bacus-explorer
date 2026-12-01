#pragma once

#include <string>

namespace bacus::core {

enum class SearchEngine {
    Google,
    DuckDuckGo,
    Bing,
    Wikipedia
};

struct AddressResult {
    std::string url;
    bool is_search = false;
    bool is_internal = false;
};

std::string encode_url_component(const std::string& input);

AddressResult resolve_address(
    const std::string& input,
    SearchEngine engine = SearchEngine::Google
);

}

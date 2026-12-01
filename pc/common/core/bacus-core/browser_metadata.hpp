#pragma once

#include <string>
#include <string_view>

namespace bacus::core {

struct BrowserMetadata {
    std::string name;
    std::string version;
    std::string company;
    std::string user_agent;
};

inline BrowserMetadata browser_metadata() {
    BrowserMetadata metadata;

    metadata.name = "Bacus Explorer";
    metadata.version = "1.0.0";
    metadata.company = "Guafguaf Company";

    metadata.user_agent =
        metadata.name + "/" + metadata.version;

    return metadata;
}

inline constexpr std::string_view browser_identifier() {
    return "com.guafguaf.bacus-explorer";
}

}

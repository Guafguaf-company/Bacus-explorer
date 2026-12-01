#pragma once

namespace bacus::core {

struct BrowserCapabilities {
    bool tabs = true;
    bool downloads = true;
    bool history = true;
    bool bookmarks = true;
    bool private_browsing = true;
    bool tracking_protection = true;
    bool extensions = false;
    bool webkit = true;
};

inline constexpr BrowserCapabilities default_capabilities() {
    return {};
}

}

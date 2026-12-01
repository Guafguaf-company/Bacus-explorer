#pragma once

#include <cstdint>
#include <string>

namespace bacus::core {

struct BrowserSettings {
    bool restore_session = true;
    bool javascript_enabled = true;
    bool images_enabled = true;
    bool cookies_enabled = true;
    bool popup_blocking = true;
    bool tracking_protection = true;
    bool private_browsing = false;

    std::uint32_t maximum_tabs = 32;

    std::string homepage = "about:newtab";
    std::string search_engine = "https://www.google.com/search?q=";
    std::string download_directory;
};

}

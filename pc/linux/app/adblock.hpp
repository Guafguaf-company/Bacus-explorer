
#pragma once

#include <webkit2/webkit2.h>
#include <string>

namespace BacusAdBlock {

bool activate(
    WebKitWebView* webview,
    const std::string& json_path
);

}

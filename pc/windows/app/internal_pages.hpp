#pragma once

#include <string>

namespace bacus::app {

// Devuelve el HTML de una página interna de Bacus Explorer.
std::string create_internal_page_html(const std::string& uri);

} // namespace bacus::app

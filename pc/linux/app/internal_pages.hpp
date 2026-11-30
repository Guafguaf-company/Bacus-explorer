#pragma once

#include <gtk/gtk.h>

#include <string>
#include <functional>

namespace bacus::app {

using InternalPageNavigate = std::function<void(const std::string&)>;

GtkWidget* create_internal_page(
    const std::string& uri,
    InternalPageNavigate navigate = {}
);

} // namespace bacus::app

#include "internal_pages.hpp"
#include "preferences.hpp"

#include <string>
#include <vector>

namespace bacus::app {
namespace {

constexpr const char* DEFAULT_CLIMA_URL =
    "https://climag.duckdns.org";

// --------------------------------------------------
// HTML ESCAPING
// --------------------------------------------------

std::string html_escape(const std::string& value) {
    std::string result;
    result.reserve(value.size());

    for (char character : value) {
        switch (character) {
        case '&':
            result += "&amp;";
            break;
        case '<':
            result += "&lt;";
            break;
        case '>':
            result += "&gt;";
            break;
        case '"':
            result += "&quot;";
            break;
        case '\'':
            result += "&#39;";
            break;
        default:
            result += character;
            break;
        }
    }

    return result;
}

// --------------------------------------------------
// INTERNAL PAGE STYLE
// --------------------------------------------------

std::string page_style() {
    return R"HTML(
<style>
:root {
    color-scheme: light dark;
    font-family: "Segoe UI", Arial, sans-serif;
}

* {
    box-sizing: border-box;
}

body {
    margin: 0;
    min-height: 100vh;
    background: #f3f4f6;
    color: #202124;
}

main {
    width: min(100% - 40px, 1000px);
    margin: 0 auto;
    padding: 48px 0;
}

h1 {
    font-size: 34px;
    margin: 0 0 10px;
}

h2 {
    font-size: 20px;
    margin: 0 0 18px;
}

p {
    color: #60656d;
    line-height: 1.6;
}

a {
    color: #2864c5;
    text-decoration: none;
}

a:hover {
    text-decoration: underline;
}

.brand {
    text-align: center;
    margin-bottom: 28px;
}

.brand-symbol {
    font-size: 58px;
    margin-bottom: 8px;
}

.search-box {
    display: flex;
    gap: 8px;
    max-width: 650px;
    margin: 28px auto;
}

.search-box input {
    flex: 1;
    min-width: 0;
    padding: 15px;
    border: 1px solid #c9cdd3;
    border-radius: 10px;
    font-size: 16px;
}

.search-box button,
.action {
    padding: 12px 18px;
    border: 0;
    border-radius: 9px;
    background: #2864c5;
    color: white;
    cursor: pointer;
    font-size: 14px;
}

.shortcuts {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(160px, 1fr));
    gap: 14px;
    margin-top: 28px;
}

.shortcut {
    display: block;
    padding: 22px 14px;
    border: 1px solid #d9dce1;
    border-radius: 12px;
    background: white;
    color: inherit;
    text-align: center;
    overflow-wrap: anywhere;
}

.shortcut-symbol {
    font-size: 28px;
    margin-bottom: 10px;
}

.shortcut-name {
    font-weight: 700;
}

.shortcut-address {
    margin-top: 6px;
    font-size: 11px;
    color: #777;
}

.section {
    margin: 22px 0;
    padding: 22px;
    border: 1px solid #d9dce1;
    border-radius: 12px;
    background: white;
}

.setting {
    display: flex;
    justify-content: space-between;
    gap: 18px;
    padding: 12px 0;
    border-bottom: 1px solid #eceef1;
}

.setting:last-child {
    border-bottom: 0;
}

.setting-name {
    font-weight: 600;
}

.setting-value {
    color: #666;
    text-align: right;
    overflow-wrap: anywhere;
}

.footer {
    margin-top: 36px;
    text-align: center;
    font-size: 12px;
    color: #777;
}

@media (prefers-color-scheme: dark) {
    body {
        background: #17191d;
        color: #eceff4;
    }

    p {
        color: #b0b6c0;
    }

    .section,
    .shortcut {
        background: #22252b;
        border-color: #383d46;
    }

    .setting {
        border-color: #383d46;
    }

    .setting-value,
    .shortcut-address {
        color: #aeb5c0;
    }

    .search-box input {
        background: #22252b;
        color: white;
        border-color: #454b56;
    }
}
</style>
)HTML";
}

// --------------------------------------------------
// HTML DOCUMENT
// --------------------------------------------------

std::string document(
    const std::string& title,
    const std::string& content
) {
    return
        "<!DOCTYPE html>"
        "<html lang=\"es\">"
        "<head>"
        "<meta charset=\"UTF-8\">"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
        "<title>" + html_escape(title) + "</title>"
        + page_style() +
        "</head>"
        "<body>"
        + content +
        "</body>"
        "</html>";
}

// --------------------------------------------------
// SHORTCUTS
// --------------------------------------------------

struct Shortcut {
    std::string name;
    std::string uri;
    std::string symbol;
};

std::vector<Shortcut> default_shortcuts() {
    return {
        {"Google", "https://www.google.com", "G"},
        {"YouTube", "https://www.youtube.com", "▶"},
        {"Wikipedia", "https://es.wikipedia.org", "W"},
        {"GitHub", "https://github.com", "⌘"},
        {"DuckDuckGo", "https://duckduckgo.com", "D"},
        {"Clima G", DEFAULT_CLIMA_URL, "☁"}
    };
}

std::string create_shortcut_cards() {
    std::string result = "<div class=\"shortcuts\">";

    for (const auto& shortcut : default_shortcuts()) {
        result +=
            "<a class=\"shortcut\" href=\"" +
            html_escape(shortcut.uri) +
            "\">"
            "<div class=\"shortcut-symbol\">" +
            html_escape(shortcut.symbol) +
            "</div>"
            "<div class=\"shortcut-name\">" +
            html_escape(shortcut.name) +
            "</div>"
            "<div class=\"shortcut-address\">" +
            html_escape(shortcut.uri) +
            "</div>"
            "</a>";
    }

    result += "</div>";
    return result;
}

// --------------------------------------------------
// ABOUT:BLANK
// --------------------------------------------------

std::string create_blank_page() {
    return document("Página en blanco", "");
}

// --------------------------------------------------
// ABOUT:NEWTAB
// --------------------------------------------------

std::string create_new_tab_page() {
    const bool clima_enabled =
        get_boolean_preference("clima_g", "enabled", true);

    const std::string clima_url =
        get_preference(
            "clima_g",
            "url",
            DEFAULT_CLIMA_URL
        );

    std::string content =
        "<main>"
        "<header class=\"brand\">"
        "<div class=\"brand-symbol\">🐢</div>"
        "<h1>Bacus Explorer</h1>"
        "<p>Tu navegador, tu espacio.</p>"
        "</header>"

        "<form class=\"search-box\" action=\"https://www.google.com/search\" method=\"get\">"
        "<input type=\"search\" name=\"q\" "
        "placeholder=\"Buscar en Internet o escribir una dirección...\" "
        "autofocus>"
        "<button type=\"submit\">Buscar</button>"
        "</form>"

        "<section>"
        "<h2>Accesos rápidos</h2>"
        + create_shortcut_cards() +
        "</section>";

    if (clima_enabled) {
        content +=
            "<section class=\"section\">"
            "<h2>Clima G</h2>"
            "<p>Consulta el tiempo desde Clima G.</p>"
            "<a class=\"action\" href=\"" +
            html_escape(clima_url) +
            "\">Abrir Clima G</a>"
            "</section>";
    }

    content +=
        "<footer class=\"footer\">"
        "Bacus Explorer · Guafguaf Company"
        "</footer>"
        "</main>";

    return document("Nueva pestaña - Bacus Explorer", content);
}

// --------------------------------------------------
// SETTINGS
// --------------------------------------------------

std::string setting_row(
    const std::string& name,
    const std::string& value
) {
    return
        "<div class=\"setting\">"
        "<span class=\"setting-name\">" +
        html_escape(name) +
        "</span>"
        "<span class=\"setting-value\">" +
        html_escape(value) +
        "</span>"
        "</div>";
}

std::string boolean_value(bool value) {
    return value ? "Activado" : "Desactivado";
}

std::string create_settings_page() {
    const std::string homepage =
        get_preference("general", "homepage", "about:newtab");

    const std::string search_engine =
        get_preference("search", "engine", "Google");

    const std::string theme =
        get_preference("appearance", "theme", "Sistema");

    const std::string background =
        get_preference("appearance", "background_image", "");

    const std::string downloads =
        get_preference("downloads", "directory", "");

    const std::string clima_url =
        get_preference("clima_g", "url", DEFAULT_CLIMA_URL);

    std::string content =
        "<main>"
        "<h1>Configuración de Bacus Explorer</h1>"
        "<p>Preferencias guardadas en este dispositivo.</p>"

        "<section class=\"section\">"
        "<h2>General</h2>" +
        setting_row("Página de inicio", homepage) +
        setting_row(
            "Restaurar pestañas anteriores",
            boolean_value(get_boolean_preference(
                "general", "restore_tabs", true))
        ) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Búsqueda</h2>" +
        setting_row("Buscador predeterminado", search_engine) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Apariencia</h2>" +
        setting_row("Tema", theme) +
        setting_row(
            "Imagen de fondo",
            background.empty() ? "Sin imagen" : background
        ) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Privacidad y seguridad</h2>" +
        setting_row(
            "Protección contra rastreo",
            boolean_value(get_boolean_preference(
                "privacy", "tracking_protection", true))
        ) +
        setting_row(
            "Eliminar cookies al cerrar",
            boolean_value(get_boolean_preference(
                "privacy", "clear_cookies", false))
        ) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Bacus Vault</h2>" +
        setting_row(
            "Bacus Vault",
            boolean_value(get_boolean_preference(
                "vault", "enabled", false))
        ) +
        setting_row(
            "Bloqueo automático",
            boolean_value(get_boolean_preference(
                "vault", "automatic_lock", true))
        ) +
        "<p>El almacenamiento cifrado se implementará en una etapa posterior.</p>"
        "</section>"

        "<section class=\"section\">"
        "<h2>Extensiones</h2>" +
        setting_row(
            "Sistema de extensiones",
            boolean_value(get_boolean_preference(
                "extensions", "enabled", true))
        ) +
        setting_row(
            "Modo desarrollador",
            boolean_value(get_boolean_preference(
                "extensions", "developer_mode", false))
        ) +
        "<p>El administrador de extensiones se implementará en una etapa posterior.</p>"
        "</section>"

        "<section class=\"section\">"
        "<h2>Clima G</h2>" +
        setting_row(
            "Mostrar Clima G en nueva pestaña",
            boolean_value(get_boolean_preference(
                "clima_g", "enabled", true))
        ) +
        setting_row(
            "Ubicación automática",
            boolean_value(get_boolean_preference(
                "clima_g", "automatic_location", true))
        ) +
        setting_row("Dirección de Clima G", clima_url) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Descargas</h2>" +
        setting_row("Carpeta de descargas", downloads) +
        "</section>"

        "<section class=\"section\">"
        "<h2>Rendimiento</h2>" +
        setting_row(
            "Aceleración por hardware",
            boolean_value(get_boolean_preference(
                "performance", "hardware_acceleration", true))
        ) +
        "</section>"

        "<footer class=\"footer\">"
        "<a href=\"about:newtab\">Volver a nueva pestaña</a>"
        "</footer>"
        "</main>";

    return document("Configuración - Bacus Explorer", content);
}

// --------------------------------------------------
// UNKNOWN INTERNAL PAGE
// --------------------------------------------------

std::string create_error_page(const std::string& uri) {
    const std::string content =
        "<main>"
        "<h1>Página interna no disponible</h1>"
        "<p>Esta página todavía no está implementada.</p>"
        "<p>Dirección solicitada: <strong>" +
        html_escape(uri) +
        "</strong></p>"
        "<a href=\"about:newtab\">Volver a nueva pestaña</a>"
        "</main>";

    return document("Página no disponible", content);
}

} // namespace

// --------------------------------------------------
// PUBLIC API
// --------------------------------------------------

std::string create_internal_page_html(const std::string& uri) {
    if (uri == "about:blank") {
        return create_blank_page();
    }

    if (uri == "about:newtab" || uri == "about:home") {
        return create_new_tab_page();
    }

    if (uri == "about:config" || uri == "about:settings") {
        return create_settings_page();
    }

    if (uri.rfind("about:", 0) == 0) {
        return create_error_page(uri);
    }

    return create_error_page(uri);
}

} // namespace bacus::app


#include "internal_pages.hpp"

#include <utility>
#include "preferences.hpp"

#include "bacus-core/browser_config.hpp"

#include <gtk/gtk.h>

#include <string>
#include <vector>

namespace bacus::app {

namespace {

constexpr const char* DEFAULT_CLIMA_URL = "https://climag.duckdns.org";

struct PreferencesWidgets {
    GtkWidget* homepage = nullptr;
    GtkWidget* search_engine = nullptr;
    GtkWidget* theme = nullptr;
    GtkWidget* restore_tabs = nullptr;

    GtkWidget* tracking_protection = nullptr;
    GtkWidget* clear_cookies = nullptr;

    GtkWidget* clima_enabled = nullptr;
    GtkWidget* clima_auto_location = nullptr;
    GtkWidget* clima_url = nullptr;

    GtkWidget* download_directory = nullptr;
    GtkWidget* hardware_acceleration = nullptr;

    GtkWidget* background_image = nullptr;

    GtkWidget* vault_enabled = nullptr;
    GtkWidget* vault_auto_lock = nullptr;

    GtkWidget* extensions_enabled = nullptr;
    GtkWidget* extensions_developer_mode = nullptr;

    GtkWidget* status = nullptr;
};

bool get_boolean(GKeyFile* key_file, const char* group, const char* key, bool fallback) {
    GError* error = nullptr;

    const gboolean value = g_key_file_get_boolean(key_file, group, key, &error);

    if (error != nullptr) {
        g_error_free(error);
        return fallback;
    }

    return value != FALSE;
}

void set_entry(GKeyFile* key_file, const char* group, const char* key, GtkWidget* widget) {
    const char* value = gtk_entry_get_text(GTK_ENTRY(widget));

    g_key_file_set_string(key_file, group, key, value != nullptr ? value : "");
}

void set_check(GKeyFile* key_file, const char* group, const char* key, GtkWidget* widget) {
    g_key_file_set_boolean(key_file, group, key,
                           gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget)));
}

void set_combo(GKeyFile* key_file, const char* group, const char* key, GtkWidget* widget) {
    gchar* value = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(widget));

    if (value != nullptr) {
        g_key_file_set_string(key_file, group, key, value);
        g_free(value);
    }
}

void save_preferences(GtkButton*, gpointer user_data) {
    auto* p = static_cast<PreferencesWidgets*>(user_data);

    GKeyFile* key_file = bacus::app::load_preferences();

    set_entry(key_file, "general", "homepage", p->homepage);
    set_combo(key_file, "search", "engine", p->search_engine);
    set_combo(key_file, "appearance", "theme", p->theme);

    set_check(key_file, "general", "restore_tabs", p->restore_tabs);

    set_check(key_file, "privacy", "tracking_protection", p->tracking_protection);

    set_check(key_file, "privacy", "clear_cookies", p->clear_cookies);

    set_check(key_file, "clima_g", "enabled", p->clima_enabled);

    set_check(key_file, "clima_g", "automatic_location", p->clima_auto_location);

    set_entry(key_file, "clima_g", "url", p->clima_url);

    set_entry(key_file, "downloads", "directory", p->download_directory);

    set_check(key_file, "performance", "hardware_acceleration", p->hardware_acceleration);

    set_entry(key_file, "appearance", "background_image", p->background_image);

    set_check(key_file, "vault", "enabled", p->vault_enabled);

    set_check(key_file, "vault", "automatic_lock", p->vault_auto_lock);

    set_check(key_file, "extensions", "enabled", p->extensions_enabled);

    set_check(key_file, "extensions", "developer_mode", p->extensions_developer_mode);

    if (bacus::app::save_preferences(key_file)) {
        gtk_label_set_text(GTK_LABEL(p->status),
                           "Configuración guardada correctamente.");
    } else {
        gtk_label_set_text(GTK_LABEL(p->status),
                           "No se pudo guardar la configuración.");
    }

    g_key_file_unref(key_file);
}

void reset_preferences(GtkButton*, gpointer user_data) {
    auto* p = static_cast<PreferencesWidgets*>(user_data);

    gtk_entry_set_text(GTK_ENTRY(p->homepage), "about:newtab");

    // Google es el buscador predeterminado.
    gtk_combo_box_set_active(GTK_COMBO_BOX(p->search_engine), 0);

    gtk_combo_box_set_active(GTK_COMBO_BOX(p->theme), 0);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->restore_tabs), TRUE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->tracking_protection), TRUE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clear_cookies), FALSE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clima_enabled), TRUE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clima_auto_location), TRUE);

    gtk_entry_set_text(GTK_ENTRY(p->clima_url), DEFAULT_CLIMA_URL);

    const char* downloads = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);

    gtk_entry_set_text(GTK_ENTRY(p->download_directory),
                       downloads != nullptr ? downloads : g_get_home_dir());

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->hardware_acceleration), TRUE);

    gtk_entry_set_text(GTK_ENTRY(p->background_image), "");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->vault_enabled), FALSE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->vault_auto_lock), TRUE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->extensions_enabled), TRUE);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->extensions_developer_mode), FALSE);

    gtk_label_set_text(GTK_LABEL(p->status), "Valores restaurados. Pulsa Guardar para aplicarlos.");
}

GtkWidget* create_section(const char* title, GtkWidget** grid_output) {
    GtkWidget* frame = gtk_frame_new(title);
    GtkWidget* grid = gtk_grid_new();

    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);

    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_container_add(GTK_CONTAINER(frame), grid);

    *grid_output = grid;

    return frame;
}

void add_setting(GtkWidget* grid, int row, const char* label, GtkWidget* control) {
    GtkWidget* text = gtk_label_new(label);

    gtk_widget_set_halign(text, GTK_ALIGN_START);
    gtk_widget_set_valign(text, GTK_ALIGN_CENTER);

    gtk_grid_attach(GTK_GRID(grid), text, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), control, 1, row, 1, 1);

    gtk_widget_set_hexpand(control, TRUE);
}

GtkWidget* create_config_page() {
    GKeyFile* key_file = bacus::app::load_preferences();

    auto* p = g_new0(PreferencesWidgets, 1);

    GtkWidget* scrolled = gtk_scrolled_window_new(nullptr, nullptr);

    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(scrolled),
        GTK_POLICY_NEVER,
        GTK_POLICY_AUTOMATIC);

    gtk_widget_set_hexpand(scrolled, TRUE);
    gtk_widget_set_vexpand(scrolled, TRUE);

    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);

    gtk_container_set_border_width(GTK_CONTAINER(root), 24);

    gtk_container_add(GTK_CONTAINER(scrolled), root);

    GtkWidget* title = gtk_label_new(nullptr);

    gtk_label_set_markup(GTK_LABEL(title), "<span size='xx-large' weight='bold'>"
                                           "Configuración de Bacus Explorer"
                                           "</span>");

    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

    GtkWidget* subtitle = gtk_label_new("Administra todas las preferencias del navegador.");

    gtk_widget_set_halign(subtitle, GTK_ALIGN_START);

    gtk_box_pack_start(GTK_BOX(root), subtitle, FALSE, FALSE, 0);

    // General
    GtkWidget* general_grid = nullptr;

    GtkWidget* general = create_section("General", &general_grid);

    p->homepage = gtk_entry_new();

    const std::string saved_homepage =
        bacus::app::get_preference(
            key_file, "general", "homepage", "about:newtab");

    gtk_entry_set_text(
        GTK_ENTRY(p->homepage),
        saved_homepage == "about:home"
            ? "about:newtab"
            : saved_homepage.c_str());

    add_setting(general_grid, 0, "Página de inicio", p->homepage);

    p->restore_tabs = gtk_check_button_new_with_label("Restaurar pestañas anteriores al iniciar");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->restore_tabs),
                                 get_boolean(key_file, "general", "restore_tabs", true));

    gtk_grid_attach(GTK_GRID(general_grid), p->restore_tabs, 0, 1, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), general, FALSE, FALSE, 0);

    // Search
    GtkWidget* search_grid = nullptr;

    GtkWidget* search = create_section("Búsqueda", &search_grid);

    p->search_engine = gtk_combo_box_text_new();

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->search_engine), "Google");

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->search_engine), "DuckDuckGo");

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->search_engine), "Bing");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->search_engine), "Wikipedia");

    const std::string search_value = bacus::app::get_preference(key_file, "search", "engine", "Google");

    int search_index = 0;

    if (search_value == "DuckDuckGo") {
        search_index = 1;
    } else if (search_value == "Bing") {
        search_index = 2;
    } else if (search_value == "Wikipedia") {
        search_index = 3;
    }

    gtk_combo_box_set_active(GTK_COMBO_BOX(p->search_engine), search_index);

    add_setting(search_grid, 0, "Buscador predeterminado", p->search_engine);

    gtk_box_pack_start(GTK_BOX(root), search, FALSE, FALSE, 0);

    // Appearance
    GtkWidget* appearance_grid = nullptr;

    GtkWidget* appearance = create_section("Apariencia", &appearance_grid);

    p->theme = gtk_combo_box_text_new();

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->theme), "Sistema");

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->theme), "Claro");

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(p->theme), "Oscuro");

    const std::string theme_value = bacus::app::get_preference(key_file, "appearance", "theme", "Sistema");

    int theme_index = 0;

    if (theme_value == "Claro") {
        theme_index = 1;
    } else if (theme_value == "Oscuro") {
        theme_index = 2;
    }

    gtk_combo_box_set_active(GTK_COMBO_BOX(p->theme), theme_index);

    add_setting(appearance_grid, 0, "Tema del navegador", p->theme);

    p->background_image = gtk_entry_new();

    gtk_entry_set_placeholder_text(GTK_ENTRY(p->background_image), "Ruta de una imagen local");

    gtk_entry_set_text(GTK_ENTRY(p->background_image),
                       bacus::app::get_preference(key_file, "appearance", "background_image", "").c_str());

    add_setting(appearance_grid, 1, "Fondo de about:newtab", p->background_image);

    GtkWidget* background_button = gtk_button_new_with_label("Seleccionar imagen...");

    gtk_grid_attach(GTK_GRID(appearance_grid), background_button, 1, 2, 1, 1);

    g_signal_connect(
        background_button, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* widgets = static_cast<PreferencesWidgets*>(data);

            GtkWidget* dialog = gtk_file_chooser_dialog_new(
                "Seleccionar fondo de pantalla", nullptr, GTK_FILE_CHOOSER_ACTION_OPEN, "Cancelar",
                GTK_RESPONSE_CANCEL, "Seleccionar", GTK_RESPONSE_ACCEPT, nullptr);

            GtkFileFilter* filter = gtk_file_filter_new();

            gtk_file_filter_set_name(filter, "Imágenes");

            gtk_file_filter_add_mime_type(filter, "image/png");
            gtk_file_filter_add_mime_type(filter, "image/jpeg");
            gtk_file_filter_add_mime_type(filter, "image/webp");

            gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

            if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
                gchar* filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));

                if (filename != nullptr) {
                    gtk_entry_set_text(GTK_ENTRY(widgets->background_image), filename);

                    g_free(filename);
                }
            }

            gtk_widget_destroy(dialog);
        }),
        p);

    gtk_box_pack_start(GTK_BOX(root), appearance, FALSE, FALSE, 0);

    // Privacy
    GtkWidget* privacy_grid = nullptr;

    GtkWidget* privacy = create_section("Privacidad y seguridad", &privacy_grid);

    p->tracking_protection = gtk_check_button_new_with_label("Protección contra rastreo");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->tracking_protection),
                                 get_boolean(key_file, "privacy", "tracking_protection", true));

    gtk_grid_attach(GTK_GRID(privacy_grid), p->tracking_protection, 0, 0, 2, 1);

    p->clear_cookies = gtk_check_button_new_with_label("Eliminar cookies al cerrar el navegador");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clear_cookies),
                                 get_boolean(key_file, "privacy", "clear_cookies", false));

    gtk_grid_attach(GTK_GRID(privacy_grid), p->clear_cookies, 0, 1, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), privacy, FALSE, FALSE, 0);

    // Bacus Vault
    GtkWidget* vault_grid = nullptr;

    GtkWidget* vault = create_section("Bacus Vault", &vault_grid);

    p->vault_enabled = gtk_check_button_new_with_label("Habilitar Bacus Vault");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->vault_enabled),
                                 get_boolean(key_file, "vault", "enabled", false));

    gtk_grid_attach(GTK_GRID(vault_grid), p->vault_enabled, 0, 0, 2, 1);

    p->vault_auto_lock = gtk_check_button_new_with_label("Bloqueo automático");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->vault_auto_lock),
                                 get_boolean(key_file, "vault", "automatic_lock", true));

    gtk_grid_attach(GTK_GRID(vault_grid), p->vault_auto_lock, 0, 1, 2, 1);

    GtkWidget* vault_info =
        gtk_label_new("El almacenamiento cifrado y la administración "
                      "de contraseñas se implementarán en una etapa posterior.");

    gtk_label_set_line_wrap(GTK_LABEL(vault_info), TRUE);

    gtk_grid_attach(GTK_GRID(vault_grid), vault_info, 0, 2, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), vault, FALSE, FALSE, 0);

    // Extensions
    GtkWidget* extensions_grid = nullptr;

    GtkWidget* extensions = create_section("Extensiones", &extensions_grid);

    p->extensions_enabled = gtk_check_button_new_with_label("Habilitar sistema de extensiones");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->extensions_enabled),
                                 get_boolean(key_file, "extensions", "enabled", true));

    gtk_grid_attach(GTK_GRID(extensions_grid), p->extensions_enabled, 0, 0, 2, 1);

    p->extensions_developer_mode = gtk_check_button_new_with_label("Activar modo desarrollador");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->extensions_developer_mode),
                                 get_boolean(key_file, "extensions", "developer_mode", false));

    gtk_grid_attach(GTK_GRID(extensions_grid), p->extensions_developer_mode, 0, 1, 2, 1);

    GtkWidget* extensions_info = gtk_label_new("El administrador e instalador de extensiones "
                                               "se implementarán próximamente.");

    gtk_label_set_line_wrap(GTK_LABEL(extensions_info), TRUE);

    gtk_grid_attach(GTK_GRID(extensions_grid), extensions_info, 0, 2, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), extensions, FALSE, FALSE, 0);

    // Clima G
    GtkWidget* clima_grid = nullptr;

    GtkWidget* clima = create_section("Clima G", &clima_grid);

    p->clima_enabled = gtk_check_button_new_with_label("Mostrar Clima G en about:newtab");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clima_enabled),
                                 get_boolean(key_file, "clima_g", "enabled", true));

    gtk_grid_attach(GTK_GRID(clima_grid), p->clima_enabled, 0, 0, 2, 1);

    p->clima_auto_location = gtk_check_button_new_with_label("Solicitar ubicación automática");

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(p->clima_auto_location),
                                 get_boolean(key_file, "clima_g", "automatic_location", true));

    gtk_grid_attach(GTK_GRID(clima_grid), p->clima_auto_location, 0, 1, 2, 1);

    p->clima_url = gtk_entry_new();

    gtk_entry_set_text(GTK_ENTRY(p->clima_url),
                       bacus::app::get_preference(key_file, "clima_g", "url", DEFAULT_CLIMA_URL).c_str());

    add_setting(clima_grid, 2, "Dirección de Clima G", p->clima_url);

    gtk_box_pack_start(GTK_BOX(root), clima, FALSE, FALSE, 0);

    // Downloads
    GtkWidget* downloads_grid = nullptr;

    GtkWidget* downloads = create_section("Descargas", &downloads_grid);

    p->download_directory = gtk_entry_new();

    const char* default_downloads = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);

    gtk_entry_set_text(
        GTK_ENTRY(p->download_directory),
        bacus::app::get_preference(key_file, "downloads", "directory",
                   default_downloads != nullptr ? default_downloads : g_get_home_dir())
            .c_str());

    add_setting(downloads_grid, 0, "Carpeta de descargas", p->download_directory);

    gtk_box_pack_start(GTK_BOX(root), downloads, FALSE, FALSE, 0);

    // Performance
    GtkWidget* performance_grid = nullptr;

    GtkWidget* performance = create_section("Rendimiento", &performance_grid);

    p->hardware_acceleration = gtk_check_button_new_with_label("Aceleración por hardware");

    gtk_toggle_button_set_active(
        GTK_TOGGLE_BUTTON(p->hardware_acceleration),
        get_boolean(key_file, "performance", "hardware_acceleration", true));

    gtk_grid_attach(GTK_GRID(performance_grid), p->hardware_acceleration, 0, 0, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), performance, FALSE, FALSE, 0);

    // Actions
    GtkWidget* actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    GtkWidget* save = gtk_button_new_with_label("Guardar configuración");

    GtkWidget* reset = gtk_button_new_with_label("Restaurar valores predeterminados");

    gtk_box_pack_start(GTK_BOX(actions), save, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(actions), reset, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root), actions, FALSE, FALSE, 0);

    p->status = gtk_label_new("Los cambios se guardan en este dispositivo.");

    gtk_widget_set_halign(p->status, GTK_ALIGN_START);

    gtk_box_pack_start(GTK_BOX(root), p->status, FALSE, FALSE, 0);

    g_signal_connect(save, "clicked", G_CALLBACK(save_preferences), p);

    g_signal_connect(reset, "clicked", G_CALLBACK(reset_preferences), p);

    g_object_set_data_full(G_OBJECT(root), "bacus-preferences-widgets", p, g_free);

    g_key_file_unref(key_file);

    return scrolled;
}


struct BacusShortcutEntry {
    std::string name;
    std::string uri;
};

std::vector<BacusShortcutEntry> load_shortcuts() {
    GKeyFile* key = load_preferences();
    gsize name_count = 0;
    gsize uri_count = 0;
    GError* error = nullptr;

    gchar** names = g_key_file_get_string_list(
        key, "shortcuts", "names", &name_count, &error);
    if (error) {
        g_error_free(error);
        error = nullptr;
    }

    gchar** uris = g_key_file_get_string_list(
        key, "shortcuts", "uris", &uri_count, &error);
    if (error) {
        g_error_free(error);
        error = nullptr;
    }

    std::vector<BacusShortcutEntry> result;

    if (names && uris && name_count == uri_count) {
        for (gsize i = 0; i < name_count; ++i) {
            if (names[i] && uris[i] &&
                *names[i] && *uris[i]) {
                result.push_back({names[i], uris[i]});
            }
        }
    }

    g_strfreev(names);
    g_strfreev(uris);
    g_key_file_unref(key);

    if (result.empty()) {
        result = {
            {"Google", "https://www.google.com"},
            {"YouTube", "https://www.youtube.com"},
            {"Wikipedia", "https://es.wikipedia.org"},
            {"GitHub", "https://github.com"},
            {"DuckDuckGo", "https://duckduckgo.com"},
            {"Clima G", "https://climag.duckdns.org"}
        };
    }

    return result;
}

void save_shortcuts(const std::vector<BacusShortcutEntry>& items) {
    GKeyFile* key = load_preferences();

    std::vector<const gchar*> names;
    std::vector<const gchar*> uris;

    for (const auto& item : items) {
        names.push_back(item.name.c_str());
        uris.push_back(item.uri.c_str());
    }

    g_key_file_set_string_list(
        key, "shortcuts", "names",
        names.data(), names.size());

    g_key_file_set_string_list(
        key, "shortcuts", "uris",
        uris.data(), uris.size());

    bacus::app::save_preferences(key);
    g_key_file_unref(key);
}

bool edit_shortcut_dialog(
    GtkWindow* parent,
    const char* title,
    BacusShortcutEntry& item
) {
    GtkWidget* dialog = gtk_dialog_new_with_buttons(
        title, parent, GTK_DIALOG_MODAL,
        "_Cancelar", GTK_RESPONSE_CANCEL,
        "_Guardar", GTK_RESPONSE_ACCEPT,
        nullptr);

    GtkWidget* area = gtk_dialog_get_content_area(
        GTK_DIALOG(dialog));

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_widget_set_margin_start(grid, 14);
    gtk_widget_set_margin_end(grid, 14);
    gtk_widget_set_margin_top(grid, 14);
    gtk_widget_set_margin_bottom(grid, 14);

    GtkWidget* name_label = gtk_label_new("Nombre:");
    GtkWidget* uri_label = gtk_label_new("Dirección web:");

    GtkWidget* name_entry = gtk_entry_new();
    GtkWidget* uri_entry = gtk_entry_new();

    gtk_entry_set_text(
        GTK_ENTRY(name_entry), item.name.c_str());

    gtk_entry_set_text(
        GTK_ENTRY(uri_entry), item.uri.c_str());

    gtk_entry_set_placeholder_text(
        GTK_ENTRY(name_entry), "Nombre del sitio");

    gtk_entry_set_placeholder_text(
        GTK_ENTRY(uri_entry), "https://ejemplo.com");

    gtk_widget_set_hexpand(name_entry, TRUE);
    gtk_widget_set_hexpand(uri_entry, TRUE);

    gtk_grid_attach(GTK_GRID(grid), name_label, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), name_entry, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), uri_label, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), uri_entry, 1, 1, 1, 1);

    gtk_container_add(GTK_CONTAINER(area), grid);
    gtk_widget_show_all(dialog);

    bool accepted = false;

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        const char* name = gtk_entry_get_text(GTK_ENTRY(name_entry));
        const char* uri = gtk_entry_get_text(GTK_ENTRY(uri_entry));

        if (name && *name && uri && *uri) {
            std::string address(uri);

            if (address.find("://") == std::string::npos) {
                address = "https://" + address;
            }

            if (address.rfind("https://", 0) == 0 ||
                address.rfind("http://", 0) == 0) {
                item.name = name;
                item.uri = address;
                accepted = true;
            }
        }
    }

    gtk_widget_destroy(dialog);
    return accepted;
}

struct ShortcutManagerState {
    GtkWindow* parent = nullptr;
    GtkListStore* store = nullptr;
    GtkTreeView* view = nullptr;
    std::vector<BacusShortcutEntry> items;
};

void refresh_shortcut_list(ShortcutManagerState* state) {
    gtk_list_store_clear(state->store);

    for (const auto& item : state->items) {
        GtkTreeIter iter;
        gtk_list_store_append(state->store, &iter);

        gtk_list_store_set(
            state->store, &iter,
            0, item.name.c_str(),
            1, item.uri.c_str(),
            -1);
    }
}

int selected_shortcut(ShortcutManagerState* state) {
    GtkTreeSelection* selection =
        gtk_tree_view_get_selection(state->view);

    GtkTreeModel* model = nullptr;
    GtkTreeIter iter;

    if (!gtk_tree_selection_get_selected(
            selection, &model, &iter)) {
        return -1;
    }

    GtkTreePath* path = gtk_tree_model_get_path(model, &iter);
    int* indices = gtk_tree_path_get_indices(path);
    int result = indices ? indices[0] : -1;

    gtk_tree_path_free(path);
    return result;
}

void show_shortcut_manager(
    GtkWindow* parent,
    InternalPageNavigate navigate
) {
    GtkWidget* dialog = gtk_dialog_new_with_buttons(
        "Administrar accesos rápidos",
        parent,
        GTK_DIALOG_MODAL,
        "_Cerrar", GTK_RESPONSE_CLOSE,
        nullptr);

    auto* state = new ShortcutManagerState;
    state->parent = parent;
    state->items = load_shortcuts();

    state->store = gtk_list_store_new(
        2, G_TYPE_STRING, G_TYPE_STRING);

    state->view = GTK_TREE_VIEW(
        gtk_tree_view_new_with_model(
            GTK_TREE_MODEL(state->store)));

    GtkCellRenderer* renderer = gtk_cell_renderer_text_new();

    gtk_tree_view_append_column(
        state->view,
        gtk_tree_view_column_new_with_attributes(
            "Nombre", renderer, "text", 0, nullptr));

    renderer = gtk_cell_renderer_text_new();

    gtk_tree_view_append_column(
        state->view,
        gtk_tree_view_column_new_with_attributes(
            "Dirección", renderer, "text", 1, nullptr));

    GtkWidget* area = gtk_dialog_get_content_area(
        GTK_DIALOG(dialog));

    GtkWidget* scrolled = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_widget_set_size_request(scrolled, 580, 260);

    gtk_container_add(
        GTK_CONTAINER(scrolled), GTK_WIDGET(state->view));

    gtk_box_pack_start(
        GTK_BOX(area), scrolled, TRUE, TRUE, 10);

    GtkWidget* buttons = gtk_box_new(
        GTK_ORIENTATION_HORIZONTAL, 6);

    GtkWidget* add = gtk_button_new_with_label("＋ Añadir");
    GtkWidget* edit = gtk_button_new_with_label("Editar");
    GtkWidget* remove = gtk_button_new_with_label("Eliminar");
    GtkWidget* up = gtk_button_new_with_label("↑");
    GtkWidget* down = gtk_button_new_with_label("↓");

    GtkWidget* controls[] = {add, edit, remove, up, down};

    for (GtkWidget* button : controls) {
        gtk_box_pack_start(
            GTK_BOX(buttons), button, FALSE, FALSE, 0);
    }

    gtk_box_pack_start(
        GTK_BOX(area), buttons, FALSE, FALSE, 10);

    refresh_shortcut_list(state);

    g_signal_connect(add, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* st = static_cast<ShortcutManagerState*>(data);
            BacusShortcutEntry item;

            if (edit_shortcut_dialog(
                    st->parent, "Añadir sitio", item)) {
                st->items.push_back(item);
                save_shortcuts(st->items);
                refresh_shortcut_list(st);
            }
        }), state);

    g_signal_connect(edit, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* st = static_cast<ShortcutManagerState*>(data);
            int index = selected_shortcut(st);

            if (index < 0 ||
                index >= static_cast<int>(st->items.size())) {
                return;
            }

            if (edit_shortcut_dialog(
                    st->parent, "Editar sitio", st->items[index])) {
                save_shortcuts(st->items);
                refresh_shortcut_list(st);
            }
        }), state);

    g_signal_connect(remove, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* st = static_cast<ShortcutManagerState*>(data);
            int index = selected_shortcut(st);

            if (index < 0 ||
                index >= static_cast<int>(st->items.size())) {
                return;
            }

            st->items.erase(st->items.begin() + index);
            save_shortcuts(st->items);
            refresh_shortcut_list(st);
        }), state);

    g_signal_connect(up, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* st = static_cast<ShortcutManagerState*>(data);
            int index = selected_shortcut(st);

            if (index <= 0) return;

            std::swap(st->items[index], st->items[index - 1]);
            save_shortcuts(st->items);
            refresh_shortcut_list(st);
        }), state);

    g_signal_connect(down, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* st = static_cast<ShortcutManagerState*>(data);
            int index = selected_shortcut(st);

            if (index < 0 ||
                index + 1 >= static_cast<int>(st->items.size())) {
                return;
            }

            std::swap(st->items[index], st->items[index + 1]);
            save_shortcuts(st->items);
            refresh_shortcut_list(st);
        }), state);

    gtk_widget_show_all(dialog);

    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);

    g_object_unref(state->store);
    delete state;

    if (navigate) {
        navigate("about:newtab");
    }
}


GtkWidget* create_home_page(InternalPageNavigate navigate) {
    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);

    gtk_widget_set_halign(root, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(root, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(root, TRUE);
    gtk_widget_set_vexpand(root, TRUE);

    gtk_widget_set_margin_start(root, 32);
    gtk_widget_set_margin_end(root, 32);
    gtk_widget_set_margin_top(root, 32);
    gtk_widget_set_margin_bottom(root, 32);

    // Fondo personalizado.
    GKeyFile* key_file = bacus::app::load_preferences();

    const std::string background =
        bacus::app::get_preference(
            key_file, "appearance", "background_image", "");

    g_key_file_unref(key_file);

    if (!background.empty() &&
        g_file_test(background.c_str(), G_FILE_TEST_IS_REGULAR)) {
        gchar* uri = g_filename_to_uri(background.c_str(), nullptr, nullptr);

        if (uri != nullptr) {
            gchar* css = g_strdup_printf(
                "box { background-image: url(\"%s\"); "
                "background-size: cover; "
                "background-position: center; }",
                uri);

            GtkCssProvider* provider = gtk_css_provider_new();

            gtk_css_provider_load_from_data(provider, css, -1, nullptr);

            gtk_style_context_add_provider(
                gtk_widget_get_style_context(root),
                GTK_STYLE_PROVIDER(provider),
                GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

            g_object_unref(provider);
            g_free(css);
            g_free(uri);
        }
    }

    GtkWidget* brand_image = gtk_image_new_from_icon_name(
        "bacus-explorer", GTK_ICON_SIZE_DIALOG);
    gtk_image_set_pixel_size(GTK_IMAGE(brand_image), 96);
    gtk_widget_set_halign(brand_image, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(root), brand_image, FALSE, FALSE, 8);

    GtkWidget* title = gtk_label_new(nullptr);

    gtk_label_set_markup(
        GTK_LABEL(title),
        "<span size='xx-large' weight='bold'>Bacus Explorer</span>");

    gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

    GtkWidget* subtitle = gtk_label_new("Tu navegador, tu espacio.");

    gtk_box_pack_start(GTK_BOX(root), subtitle, FALSE, FALSE, 0);

    // Búsqueda central.
    GtkWidget* search_title = gtk_label_new(
        "Buscar en Internet o escribir una dirección");

    gtk_box_pack_start(GTK_BOX(root), search_title, FALSE, FALSE, 8);

    GtkWidget* search_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    gtk_widget_set_size_request(search_row, 540, -1);

    GtkWidget* search_entry = gtk_entry_new();

    gtk_entry_set_placeholder_text(
        GTK_ENTRY(search_entry), "Buscar o introducir una dirección web...");

    gtk_entry_set_icon_from_icon_name(
        GTK_ENTRY(search_entry),
        GTK_ENTRY_ICON_PRIMARY,
        "system-search");

    gtk_widget_set_hexpand(search_entry, TRUE);

    GtkWidget* search_button = gtk_button_new_with_label("Buscar");

    gtk_box_pack_start(GTK_BOX(search_row), search_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(search_row), search_button, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root), search_row, FALSE, FALSE, 0);

    struct SearchAction {
        InternalPageNavigate navigate;
        GtkWidget* entry;
    };

    auto* search_action = new SearchAction{navigate, search_entry};

    g_signal_connect(
        search_entry, "activate",
        G_CALLBACK(+[](GtkEntry*, gpointer data) {
            auto* action = static_cast<SearchAction*>(data);
            const char* value =
                gtk_entry_get_text(GTK_ENTRY(action->entry));

            if (action->navigate && value && *value) {
                action->navigate(value);
            }
        }),
        search_action);

    g_signal_connect(
        search_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* action = static_cast<SearchAction*>(data);
            const char* value =
                gtk_entry_get_text(GTK_ENTRY(action->entry));

            if (action->navigate && value && *value) {
                action->navigate(value);
            }
        }),
        search_action);

    g_object_set_data_full(
        G_OBJECT(root), "bacus-home-search-action",
        search_action,
        +[](gpointer data) {
            delete static_cast<SearchAction*>(data);
        });

    // Accesos rápidos persistentes.
    GtkWidget* manage = gtk_button_new_with_label(
        "⚙ Administrar accesos rápidos");

    gtk_widget_set_halign(manage, GTK_ALIGN_START);

    struct ManagerAction {
        InternalPageNavigate navigate;
    };

    auto* manager_action = new ManagerAction{navigate};

    g_signal_connect_data(
        manage, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* action = static_cast<ManagerAction*>(data);
            show_shortcut_manager(nullptr, action->navigate);
        }),
        manager_action,
        +[](gpointer data, GClosure*) {
            delete static_cast<ManagerAction*>(data);
        },
        G_CONNECT_DEFAULT);

    gtk_box_pack_start(
        GTK_BOX(root), manage, FALSE, FALSE, 0);

    GtkWidget* grid = gtk_grid_new();

    gtk_grid_set_row_spacing(GTK_GRID(grid), 14);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
    gtk_widget_set_halign(grid, GTK_ALIGN_CENTER);

    const auto shortcuts = load_shortcuts();

    for (std::size_t i = 0; i < shortcuts.size(); ++i) {
        const auto& shortcut = shortcuts[i];

        GtkWidget* button = gtk_button_new();
        GtkWidget* content = gtk_box_new(
            GTK_ORIENTATION_VERTICAL, 5);

        std::string symbol_text = shortcut.name.substr(0, 1);

        if (shortcut.uri.find("youtube.com") != std::string::npos)
            symbol_text = "▶";
        else if (shortcut.uri.find("climag.duckdns.org") != std::string::npos)
            symbol_text = "☁";
        else if (shortcut.uri.find("github.com") != std::string::npos)
            symbol_text = "⌘";

        GtkWidget* symbol = gtk_label_new(symbol_text.c_str());
        GtkWidget* name = gtk_label_new(shortcut.name.c_str());

        GtkWidget* domain = gtk_label_new(
            shortcut.uri.c_str());

        gtk_widget_set_size_request(button, 175, 105);

        gtk_widget_set_halign(symbol, GTK_ALIGN_CENTER);
        gtk_widget_set_halign(name, GTK_ALIGN_CENTER);
        gtk_widget_set_halign(domain, GTK_ALIGN_CENTER);

        gtk_style_context_add_class(
            gtk_widget_get_style_context(button),
            "bacus-shortcut");

        gtk_style_context_add_class(
            gtk_widget_get_style_context(symbol),
            "bacus-shortcut-symbol");

        gtk_style_context_add_class(
            gtk_widget_get_style_context(name),
            "bacus-shortcut-name");

        gtk_style_context_add_class(
            gtk_widget_get_style_context(domain),
            "bacus-shortcut-domain");

        gtk_box_pack_start(
            GTK_BOX(content), symbol, FALSE, FALSE, 0);

        gtk_box_pack_start(
            GTK_BOX(content), name, FALSE, FALSE, 0);

        gtk_box_pack_start(
            GTK_BOX(content), domain, FALSE, FALSE, 0);

        gtk_container_add(GTK_CONTAINER(button), content);
        gtk_widget_set_tooltip_text(button, shortcut.uri.c_str());

        struct ShortcutAction {
            InternalPageNavigate navigate;
            std::string uri;
        };

        auto* action = new ShortcutAction{
            navigate, shortcut.uri
        };

        g_signal_connect_data(
            button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* item = static_cast<ShortcutAction*>(data);

                if (item->navigate) {
                    item->navigate(item->uri);
                }
            }),
            action,
            +[](gpointer data, GClosure*) {
                delete static_cast<ShortcutAction*>(data);
            },
            G_CONNECT_DEFAULT);

        gtk_grid_attach(
            GTK_GRID(grid), button,
            static_cast<int>(i % 3),
            static_cast<int>(i / 3), 1, 1);
    }

    // Estilo visual propio de los mosaicos.
    GtkCssProvider* shortcut_css = gtk_css_provider_new();

    const gchar* shortcut_styles =
        ".bacus-shortcut {"
        "  border-radius: 12px;"
        "  padding: 10px;"
        "  border: 1px solid alpha(currentColor, 0.18);"
        "  background-image: none;"
        "  background-color: alpha(currentColor, 0.045);"
        "  transition: background-color 150ms ease;"
        "}"
        ".bacus-shortcut:hover {"
        "  background-color: alpha(currentColor, 0.13);"
        "  border-color: alpha(currentColor, 0.38);"
        "}"
        ".bacus-shortcut-symbol {"
        "  font-size: 25px;"
        "  font-weight: bold;"
        "}"
        ".bacus-shortcut-name {"
        "  font-weight: bold;"
        "}"
        ".bacus-shortcut-domain {"
        "  font-size: 9px;"
        "  opacity: 0.70;"
        "}";

    gtk_css_provider_load_from_data(
        shortcut_css, shortcut_styles, -1, nullptr);

    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(shortcut_css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    g_object_unref(shortcut_css);

    gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 8);

    GtkWidget* company = gtk_label_new(bacus::core::COMPANY.data());

    gtk_box_pack_start(GTK_BOX(root), company, FALSE, FALSE, 12);

    return root;
}

GtkWidget* create_blank_page() {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    gtk_widget_set_hexpand(page, TRUE);
    gtk_widget_set_vexpand(page, TRUE);

    return page;
}

GtkWidget* create_error_page(const std::string& uri) {
    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);

    gtk_widget_set_halign(root, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(root, GTK_ALIGN_CENTER);

    GtkWidget* title = gtk_label_new("Página interna no disponible");

    gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

    GtkWidget* address = gtk_label_new(uri.c_str());

    gtk_box_pack_start(GTK_BOX(root), address, FALSE, FALSE, 0);

    GtkWidget* description = gtk_label_new("Esta página todavía no está implementada.");

    gtk_box_pack_start(GTK_BOX(root), description, FALSE, FALSE, 0);

    return root;
}

} // namespace

GtkWidget* create_internal_page(
    const std::string& uri,
    InternalPageNavigate navigate
) {
    if (uri == "about:blank") {
        return create_blank_page();
    }

    if (uri == "about:newtab") {
        return create_home_page(navigate);
    }

    if (uri == "about:config" || uri == "about:settings") {
        return create_config_page();
    }

    if (uri.rfind("about:", 0) == 0) {
        return create_error_page(uri);
    }

    return create_error_page(uri);
}

} // namespace bacus::app

#include "browser_window.hpp"
#include "bacus_location.hpp"
#include "downloads_window.hpp"

#include "bacus-core/browser_config.hpp"
#include "internal_pages.hpp"
#include "preferences.hpp"

#include <webkit2/webkit2.h>
#include <gtk/gtk.h>

#include <algorithm>
#include <memory>
#include <string>
#include <sstream>
#include <vector>

namespace bacus::app {

namespace {

std::string get_search_engine() {
    GKeyFile* key_file = load_preferences();

    std::string engine = get_preference(
        key_file, "search", "engine", "Google"
    );

    g_key_file_unref(key_file);

    if (engine != "Google" &&
        engine != "DuckDuckGo" &&
        engine != "Bing" &&
        engine != "Wikipedia") {
        engine = "Google";
    }

    return engine;
}

std::string get_homepage() {
    GKeyFile* key_file = load_preferences();

    std::string homepage = get_preference(
        key_file, "general", "homepage", "about:newtab"
    );

    g_key_file_unref(key_file);

    if (homepage.empty() || homepage == "about:home") {
        homepage = "about:newtab";
    }

    return homepage;
}

bool is_hardware_acceleration_enabled() {
    GKeyFile* key_file = load_preferences();
    GError* error = nullptr;

    const gboolean enabled = g_key_file_get_boolean(
        key_file,
        "performance",
        "hardware_acceleration",
        &error
    );

    if (error != nullptr) {
        g_error_free(error);
        g_key_file_unref(key_file);
        return true;
    }

    g_key_file_unref(key_file);
    return enabled;
}

std::string make_search_url(const std::string& query) {
    gchar* encoded = g_uri_escape_string(
        query.c_str(), nullptr, FALSE);

    if (!encoded) {
        return "https://www.google.com/";
    }

    const std::string engine = get_search_engine();
    std::string url;

    if (engine == "DuckDuckGo") {
        url = "https://duckduckgo.com/?q=";
    } else if (engine == "Bing") {
        url = "https://www.bing.com/search?q=";
    } else if (engine == "Wikipedia") {
        url = "https://es.wikipedia.org/w/index.php?search=";
    } else {
        url = "https://www.google.com/search?q=";
    }

    url += encoded;
    g_free(encoded);

    return url;
}

std::string normalize_address(const std::string& input) {
    const auto first = input.find_first_not_of(" \t\n\r");

    if (first == std::string::npos) {
        return "about:newtab";
    }

    const auto last = input.find_last_not_of(" \\t\\n\\r");
    const std::string value = input.substr(first, last - first + 1);

    // Compatibilidad: about:home ahora es about:newtab.
    if (value == "about:home") {
        return "about:newtab";
    }

    // Páginas internas de Bacus.
    if (value.rfind("about:", 0) == 0) {
        return value;
    }

    // Direcciones locales: reconocerlas antes de interpretar los dos puntos.
    if (value == "localhost" ||
        value.rfind("localhost:", 0) == 0 ||
        value.rfind("localhost/", 0) == 0) {
        return "http://" + value;
    }

    // Las URL con esquema explícito se conservan.
    if (value.find("://") != std::string::npos ||
        value.rfind("mailto:", 0) == 0 ||
        value.rfind("file:", 0) == 0 ||
        value.rfind("data:", 0) == 0) {
        return value;
    }

    // Una frase o texto con espacios se considera una búsqueda.
    if (value.find_first_of(" \t\n") != std::string::npos) {
        return make_search_url(value);
    }

    // Cualquier dirección con puntos se considera un dominio o una IP.
    // Esto también admite puertos y rutas, por ejemplo:
    // climag.duckdns.org:8080/mapa
    if (value.find('.') != std::string::npos) {
        return "https://" + value;
    }

    // Los nombres simples sin puntos se buscan.
    return make_search_url(value);
}


std::string permission_site_name(const gchar* uri) {
    if (!uri || !*uri) {
        return "este sitio";
    }

    GError* error = nullptr;
    GUri* parsed = g_uri_parse(uri, G_URI_FLAGS_NONE, &error);

    if (!parsed) {
        if (error) {
            g_error_free(error);
        }
        return "este sitio";
    }

    const gchar* host = g_uri_get_host(parsed);
    std::string result = host && *host ? host : uri;

    g_uri_unref(parsed);
    return result;
}

} // namespace

struct BrowserWindow::Impl {

    struct TabState {
        GtkWidget* page = nullptr;
        GtkWidget* stack = nullptr;
        GtkWidget* address_label = nullptr;
        GtkWidget* web_view_widget = nullptr;
        GtkWidget* internal_page = nullptr;
        GtkWidget* tab_label = nullptr;
        GtkWidget* tab_title_label = nullptr;

        WebKitWebView* web_view = nullptr;
        Impl* owner = nullptr;

        std::string address = "about:newtab";
        std::string last_http_warning_uri;
    };

    GtkWidget* window = nullptr;
    GtkWidget* notebook = nullptr;
    GtkWidget* address_entry = nullptr;

    GtkWidget* back_button = nullptr;
    GtkWidget* forward_button = nullptr;
    GtkWidget* reload_button = nullptr;
    GtkWidget* status_label = nullptr;
    GtkWidget* security_label = nullptr;
    std::unique_ptr<DownloadsWindow> downloads_window;

    struct DownloadState {
        WebKitDownload* download = nullptr;
        Impl* owner = nullptr;

        gulong received_handler = 0;
        gulong failed_handler = 0;
        gulong finished_handler = 0;

        guint64 received_bytes = 0;
        guint64 sample_bytes = 0;
        gint64 sample_time = 0;
        gint64 last_data_time = 0;
        double speed_bytes_per_second = 0.0;

        bool failed = false;
        bool finished = false;
        std::string error_message;
    };

    std::vector<std::shared_ptr<TabState>> tabs;
    std::vector<std::shared_ptr<DownloadState>> downloads;

    WebKitWebContext* download_context = nullptr;
    std::unique_ptr<BacusLocation> bacus_location;
    gulong download_started_handler = 0;
    guint download_speed_timer_id = 0;

    explicit Impl(GtkApplication* application, bool open_homepage) {
        window = gtk_application_window_new(application);

        g_signal_connect(
            window, "delete-event",
            G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer user_data) -> gboolean {
                g_application_quit(G_APPLICATION(user_data));
                return FALSE;
            }),
            application
        );

        gtk_window_set_title(
            GTK_WINDOW(window), "Bacus Explorer");

        gtk_window_set_icon_name(
            GTK_WINDOW(window), "bacus-explorer");

        downloads_window = std::make_unique<DownloadsWindow>(application);

        gtk_window_set_default_size(
            GTK_WINDOW(window),
            bacus::core::DEFAULT_WINDOW_WIDTH,
            bacus::core::DEFAULT_WINDOW_HEIGHT
        );

        GtkWidget* root = gtk_box_new(
            GTK_ORIENTATION_VERTICAL, 0);

        gtk_container_add(GTK_CONTAINER(window), root);

        GtkWidget* toolbar = gtk_box_new(
            GTK_ORIENTATION_HORIZONTAL, 5);

        gtk_container_set_border_width(
            GTK_CONTAINER(toolbar), 6);

        gtk_box_pack_start(
            GTK_BOX(root), toolbar, FALSE, FALSE, 0);

        back_button = gtk_button_new_with_label("←");
        forward_button = gtk_button_new_with_label("→");
        reload_button = gtk_button_new_with_label("↻");

        gtk_widget_set_tooltip_text(back_button, "Atrás");
        gtk_widget_set_tooltip_text(forward_button, "Adelante");
        gtk_widget_set_tooltip_text(reload_button, "Recargar");

        gtk_box_pack_start(
            GTK_BOX(toolbar), back_button, FALSE, FALSE, 0);

        gtk_box_pack_start(
            GTK_BOX(toolbar), forward_button, FALSE, FALSE, 0);

        gtk_box_pack_start(
            GTK_BOX(toolbar), reload_button, FALSE, FALSE, 0);

        address_entry = gtk_entry_new();

        gtk_entry_set_placeholder_text(
            GTK_ENTRY(address_entry),
            "Buscar o introducir una dirección"
        );

        gtk_widget_set_hexpand(address_entry, TRUE);

        gtk_box_pack_start(
            GTK_BOX(toolbar), address_entry, TRUE, TRUE, 0);

        GtkWidget* navigate_button =
            gtk_button_new_with_label("Ir");

        gtk_box_pack_start(
            GTK_BOX(toolbar), navigate_button, FALSE, FALSE, 0);

        GtkWidget* downloads_button =
            gtk_button_new_with_label("Descargas");

        gtk_widget_set_tooltip_text(
            downloads_button, "Abrir las descargas de Baco");

        gtk_box_pack_start(
            GTK_BOX(toolbar), downloads_button, FALSE, FALSE, 0);

        GtkWidget* new_tab_button =
            gtk_button_new_with_label("+");

        gtk_widget_set_tooltip_text(
            new_tab_button, "Nueva pestaña");

        gtk_box_pack_start(
            GTK_BOX(toolbar), new_tab_button, FALSE, FALSE, 0);

        notebook = gtk_notebook_new();

        gtk_notebook_set_scrollable(
            GTK_NOTEBOOK(notebook), TRUE);

        gtk_box_pack_start(
            GTK_BOX(root), notebook, TRUE, TRUE, 0);

        GtkWidget* status_bar = gtk_box_new(
            GTK_ORIENTATION_HORIZONTAL, 8);

        gtk_container_set_border_width(
            GTK_CONTAINER(status_bar), 5);

        status_label = gtk_label_new(
            "Bacus Explorer 0.1.0 | WebKitGTK");

        gtk_widget_set_halign(
            status_label, GTK_ALIGN_START);

        gtk_widget_set_hexpand(status_label, TRUE);

        security_label = gtk_label_new("🛡 Bacus Protection · Sin verificar");

        gtk_widget_set_halign(
            security_label, GTK_ALIGN_END);

        gtk_box_pack_start(
            GTK_BOX(status_bar), status_label, TRUE, TRUE, 0);

        gtk_box_pack_end(
            GTK_BOX(status_bar), security_label, FALSE, FALSE, 0);

        gtk_box_pack_start(
            GTK_BOX(root), status_bar, FALSE, FALSE, 0);

        g_signal_connect(
            navigate_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                static_cast<Impl*>(data)->navigate();
            }), this);

        g_signal_connect(
            address_entry, "activate",
            G_CALLBACK(+[](GtkEntry*, gpointer data) {
                static_cast<Impl*>(data)->navigate();
            }), this);

        g_signal_connect(
            downloads_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                self->downloads_window->show();
            }), this);

        g_signal_connect(
            new_tab_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                static_cast<Impl*>(data)->add_tab();
            }), this);

        g_signal_connect(
            back_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                auto tab = self->current_tab();

                if (tab && webkit_web_view_can_go_back(tab->web_view)) {
                    webkit_web_view_go_back(tab->web_view);
                }
            }), this);

        g_signal_connect(
            forward_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                auto tab = self->current_tab();

                if (tab && webkit_web_view_can_go_forward(tab->web_view)) {
                    webkit_web_view_go_forward(tab->web_view);
                }
            }), this);

        g_signal_connect(
            reload_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                auto tab = self->current_tab();

                if (tab) {
                    webkit_web_view_reload(tab->web_view);
                }
            }), this);

        g_signal_connect(
            notebook, "switch-page",
            G_CALLBACK(+[](GtkNotebook*, GtkWidget*, guint, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                self->update_address();
                self->update_navigation_buttons();

                auto tab = self->current_tab();
                self->update_security_indicator(
                    tab ? tab->web_view : nullptr);
            }), this);

        download_context = webkit_web_context_get_default();

        // Proveedor de ubicación propio; no utiliza GeoClue.
        bacus_location = std::make_unique<BacusLocation>(
            download_context
        );

        // Rechazar conexiones con errores de certificados TLS.
        WebKitWebsiteDataManager* website_data_manager =
            webkit_web_context_get_website_data_manager(download_context);

        webkit_website_data_manager_set_tls_errors_policy(
            website_data_manager,
            WEBKIT_TLS_ERRORS_POLICY_FAIL
        );

        download_started_handler = g_signal_connect(
            download_context,
            "download-started",
            G_CALLBACK(+[](WebKitWebContext*, WebKitDownload* download, gpointer data) {
                auto* self = static_cast<Impl*>(data);
                g_print("[Bacus] download-started detectado\n");

                auto state = std::make_shared<DownloadState>();
                state->download = WEBKIT_DOWNLOAD(g_object_ref(download));
                state->owner = self;
                state->sample_time = g_get_monotonic_time();
                state->last_data_time = state->sample_time;

                DownloadState* current = state.get();

                current->received_handler = g_signal_connect(
                    download, "received-data",
                    G_CALLBACK(+[](WebKitDownload*, guint64 data_length, gpointer user_data) {
                        auto* item = static_cast<DownloadState*>(user_data);

                        item->received_bytes += data_length;

                        const gint64 now = g_get_monotonic_time();
                        item->last_data_time = now;
                        const gint64 elapsed = now - item->sample_time;

                        if (elapsed >= 250000) {
                            const guint64 difference =
                                item->received_bytes - item->sample_bytes;

                            item->speed_bytes_per_second =
                                static_cast<double>(difference) * 1000000.0 /
                                static_cast<double>(elapsed);

                            item->sample_bytes = item->received_bytes;
                            item->sample_time = now;

                            item->owner->update_download_status();
                        }
                    }),
                    current
                );

                current->failed_handler = g_signal_connect(
                    download, "failed",
                    G_CALLBACK(+[](WebKitDownload*, GError* error, gpointer user_data) {
                        auto* item = static_cast<DownloadState*>(user_data);

                        item->failed = true;
                        item->speed_bytes_per_second = 0.0;

                        if (error && error->message) {
                            item->error_message = error->message;
                        }

                        item->owner->update_download_status();
                    }),
                    current
                );

                current->finished_handler = g_signal_connect(
                    download, "finished",
                    G_CALLBACK(+[](WebKitDownload*, gpointer user_data) {
                        auto* item = static_cast<DownloadState*>(user_data);

                        item->finished = true;
                        item->speed_bytes_per_second = 0.0;

                        item->owner->update_download_status();
                    }),
                    current
                );

                self->downloads.push_back(std::move(state));
                self->update_download_status();
            }),
            this
        );

        download_speed_timer_id = g_timeout_add(
            250,
            +[](gpointer data) -> gboolean {
                auto* self = static_cast<Impl*>(data);
                const gint64 now = g_get_monotonic_time();
                bool changed = false;

                for (const auto& item : self->downloads) {
                    if (!item->finished && !item->failed &&
                        item->speed_bytes_per_second > 0.0 &&
                        now - item->last_data_time >= 750000) {
                        item->speed_bytes_per_second = 0.0;
                        changed = true;
                    }
                }

                if (changed) {
                    self->update_download_status();
                }

                return G_SOURCE_CONTINUE;
            },
            this
        );

        add_tab(open_homepage ? get_homepage() : "about:newtab");
    }

    ~Impl() {
        if (download_speed_timer_id != 0) {
            g_source_remove(download_speed_timer_id);
            download_speed_timer_id = 0;
        }

        if (download_context && download_started_handler != 0 &&
            g_signal_handler_is_connected(
                download_context, download_started_handler)) {
            g_signal_handler_disconnect(
                download_context, download_started_handler);
        }

        for (const auto& item : downloads) {
            if (!item->download) {
                continue;
            }

            if (item->received_handler &&
                g_signal_handler_is_connected(
                    item->download, item->received_handler)) {
                g_signal_handler_disconnect(
                    item->download, item->received_handler);
            }

            if (item->failed_handler &&
                g_signal_handler_is_connected(
                    item->download, item->failed_handler)) {
                g_signal_handler_disconnect(
                    item->download, item->failed_handler);
            }

            if (item->finished_handler &&
                g_signal_handler_is_connected(
                    item->download, item->finished_handler)) {
                g_signal_handler_disconnect(
                    item->download, item->finished_handler);
            }

            g_object_unref(item->download);
            item->download = nullptr;
        }
    }

    std::shared_ptr<TabState> current_tab() {
        const int index = gtk_notebook_get_current_page(
            GTK_NOTEBOOK(notebook));

        if (index < 0 ||
            static_cast<std::size_t>(index) >= tabs.size()) {
            return nullptr;
        }

        return tabs[static_cast<std::size_t>(index)];
    }

    bool is_active_tab(const TabState* tab) {
        const auto active = current_tab();
        return active && active.get() == tab;
    }

    void set_status(const std::string& message) {
        gtk_label_set_text(
            GTK_LABEL(status_label), message.c_str());
    }

    void update_security_indicator(
        WebKitWebView* view,
        bool loading = false
    ) {
        if (!view) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#777777\">🛡 Bacus Protection · Sin verificar</span>");
            gtk_widget_set_tooltip_text(
                security_label, "No hay una página web activa");
            return;
        }

        const gchar* uri = webkit_web_view_get_uri(view);

        if (!uri) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#777777\">🛡 Bacus Protection · Sin verificar</span>");
            gtk_widget_set_tooltip_text(
                security_label, "La página todavía no tiene dirección");
            return;
        }

        gchar* scheme = g_uri_parse_scheme(uri);

        if (!scheme) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#777777\">🛡 Bacus Protection · Página interna</span>");
            gtk_widget_set_tooltip_text(
                security_label, "Página interna de Bacus Explorer");
            return;
        }

        const bool is_https =
            g_ascii_strcasecmp(scheme, "https") == 0;

        const bool is_http =
            g_ascii_strcasecmp(scheme, "http") == 0;

        g_free(scheme);

        if (is_http) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#c62828\"><b>🐢🤬💢 @#%!? · 🛡 Bacus Protection · NO SEGURO</b></span>");
            gtk_widget_set_tooltip_text(
                security_label,
                "HTTP no cifra la conexión. No ingreses información privada.");
            return;
        }

        if (!is_https) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#777777\">🛡 Bacus Protection · Sin verificar</span>");
            gtk_widget_set_tooltip_text(
                security_label,
                "No se ha verificado un certificado HTTPS");
            return;
        }

        if (loading) {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#777777\">🛡 Bacus Protection · Verificando certificado...</span>");
            gtk_widget_set_tooltip_text(
                security_label,
                "WebKit está comprobando la conexión HTTPS");
            return;
        }

        GTlsCertificate* certificate = nullptr;
        GTlsCertificateFlags errors =
            static_cast<GTlsCertificateFlags>(0);

        const gboolean has_tls_info =
            webkit_web_view_get_tls_info(
                view, &certificate, &errors);

        if (has_tls_info &&
            certificate != nullptr &&
            errors == static_cast<GTlsCertificateFlags>(0)) {

            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#16803c\"><b>🛡 Bacus Protection · HTTPS VERIFICADO</b></span>");

            gtk_widget_set_tooltip_text(
                security_label,
                "Certificado TLS disponible y sin errores informados por WebKit");
        } else {
            gtk_label_set_markup(
                GTK_LABEL(security_label),
                "<span foreground=\"#c62828\"><b>🐢🤬💢 @#%!? · 🛡 Bacus Protection · NO VERIFICADO</b></span>");

            gtk_widget_set_tooltip_text(
                security_label,
                "No se pudo confirmar un certificado TLS válido");
        }
    }

    void update_download_status() {
        std::size_t active = 0;
        double total_speed = 0.0;

        std::vector<DownloadViewItem> visual_items;
        visual_items.reserve(downloads.size());

        for (const auto& item : downloads) {
            DownloadViewItem visual;

            visual.filename = "Descarga";

            if (item->download) {
                WebKitURIResponse* response =
                    webkit_download_get_response(item->download);

                if (response) {
                    const gchar* suggested =
                        webkit_uri_response_get_suggested_filename(
                            response);

                    if (suggested && *suggested) {
                        visual.filename = suggested;
                    }
                }

                visual.progress =
                    webkit_download_get_estimated_progress(
                        item->download);
            }

            if (!(visual.progress >= 0.0)) {
                visual.progress = 0.0;
            }

            if (visual.progress > 1.0) {
                visual.progress = 1.0;
            }

            if (item->finished) {
                visual.progress = 1.0;
                visual.status = DownloadVisualStatus::Completed;
            } else if (item->failed) {
                visual.status = DownloadVisualStatus::Failed;
            } else {
                visual.status = DownloadVisualStatus::Active;
                ++active;
                total_speed += item->speed_bytes_per_second;
            }

            visual.speed_bytes_per_second =
                item->speed_bytes_per_second;

            visual_items.push_back(std::move(visual));
        }

        if (downloads_window) {
            downloads_window->update(visual_items);
        }

        gchar* message = g_strdup_printf(
            "Descargas activas: %zu | Velocidad: %.1f KB/s",
            active,
            total_speed / 1024.0
        );

        set_status(message);
        g_free(message);
    }

    void update_address() {
        auto tab = current_tab();

        if (!tab) {
            return;
        }

        gtk_entry_set_text(
            GTK_ENTRY(address_entry), tab->address.c_str());
    }

    void update_navigation_buttons() {
        auto tab = current_tab();

        gtk_widget_set_sensitive(
            back_button,
            tab && webkit_web_view_can_go_back(tab->web_view));

        gtk_widget_set_sensitive(
            forward_button,
            tab && webkit_web_view_can_go_forward(tab->web_view));
    }

    void update_tab_title(
        const std::shared_ptr<TabState>& tab) {

        const gchar* title =
            webkit_web_view_get_title(tab->web_view);

        if (title && *title) {
            gtk_label_set_text(
                GTK_LABEL(tab->tab_title_label), title);
        } else {
            gtk_label_set_text(
                GTK_LABEL(tab->tab_title_label), "Nueva pestaña");
        }
    }

    void show_internal_page(
        const std::shared_ptr<TabState>& tab,
        const std::string& uri) {

        if (tab->internal_page) {
            gtk_container_remove(
                GTK_CONTAINER(tab->stack),
                tab->internal_page);

            tab->internal_page = nullptr;
        }

        std::weak_ptr<TabState> weak_tab = tab;

        tab->internal_page = create_internal_page(
            uri,
            [this, weak_tab](const std::string& destination) {
                if (auto target = weak_tab.lock()) {
                    navigate_to(target, destination);
                }
            }
        );

        if (!tab->internal_page) {
            tab->internal_page = gtk_label_new(
                "No se pudo crear la página interna.");
        }

        gtk_stack_add_named(
            GTK_STACK(tab->stack),
            tab->internal_page,
            "internal"
        );

        gtk_widget_show_all(tab->internal_page);

        gtk_stack_set_visible_child_name(
            GTK_STACK(tab->stack), "internal");

        tab->address = uri;

        update_tab_title(tab);
        update_address();
        update_navigation_buttons();

        set_status("Página interna de Bacus Explorer");
    }

    void navigate_to(
        const std::shared_ptr<TabState>& tab,
        const std::string& destination) {

        if (!tab) {
            return;
        }

        const std::string uri =
            normalize_address(destination);

        tab->address = uri;

        if (uri.rfind("about:", 0) == 0) {
            webkit_web_view_stop_loading(tab->web_view);
            show_internal_page(tab, uri);
            return;
        }

        if (tab->internal_page) {
            gtk_container_remove(
                GTK_CONTAINER(tab->stack),
                tab->internal_page);

            tab->internal_page = nullptr;
        }

        gtk_stack_set_visible_child_name(
            GTK_STACK(tab->stack), "web");

        update_address();
        set_status("Cargando página...");

        webkit_web_view_load_uri(
            tab->web_view, uri.c_str());
    }

    void navigate() {
        auto tab = current_tab();

        if (!tab) {
            return;
        }

        const gchar* text =
            gtk_entry_get_text(GTK_ENTRY(address_entry));

        navigate_to(tab, text ? text : "");
    }

    void close_tab(TabState* target) {
        if (!target) {
            return;
        }

        auto it = tabs.begin();

        while (it != tabs.end() && it->get() != target) {
            ++it;
        }

        if (it == tabs.end()) {
            return;
        }

        auto tab = *it;
        const int page_index = gtk_notebook_page_num(
            GTK_NOTEBOOK(notebook), tab->page);

        if (page_index < 0) {
            return;
        }

        webkit_web_view_stop_loading(tab->web_view);

        tabs.erase(it);

        gtk_notebook_remove_page(
            GTK_NOTEBOOK(notebook), page_index);

        gtk_widget_destroy(tab->page);

        if (tabs.empty()) {
            add_tab();
            return;
        }

        update_address();
        update_navigation_buttons();
        set_status("Pestaña cerrada");
    }

    void add_tab(const std::string& initial_uri = "about:newtab") {
        auto tab = std::make_shared<TabState>();
        tab->owner = this;

        tab->page = gtk_box_new(
            GTK_ORIENTATION_VERTICAL, 0);

        tab->stack = gtk_stack_new();

        gtk_widget_set_hexpand(tab->stack, TRUE);
        gtk_widget_set_vexpand(tab->stack, TRUE);

        gtk_box_pack_start(
            GTK_BOX(tab->page),
            tab->stack, TRUE, TRUE, 0);

        tab->web_view_widget = webkit_web_view_new();

        tab->web_view = WEBKIT_WEB_VIEW(
            tab->web_view_widget);

        // Identidad propia de Bacus Explorer, conservando el User-Agent de WebKit.
        WebKitSettings* settings =
            webkit_web_view_get_settings(tab->web_view);

        // Aceleración configurable desde las preferencias de Bacus.
        webkit_settings_set_hardware_acceleration_policy(
            settings,
            is_hardware_acceleration_enabled()
                ? WEBKIT_HARDWARE_ACCELERATION_POLICY_ON_DEMAND
                : WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER
        );

        webkit_settings_set_user_agent_with_application_details(
            settings,
            "BacusExplorer",
            BACUS_EXPLORER_VERSION
        );

        gtk_stack_add_named(
            GTK_STACK(tab->stack),
            tab->web_view_widget,
            "web");

        g_signal_connect(
            tab->web_view, "notify::uri",
            G_CALLBACK(+[](GObject* object, GParamSpec*, gpointer data) {
                auto* tab = static_cast<TabState*>(data);
                const gchar* uri = webkit_web_view_get_uri(
                    WEBKIT_WEB_VIEW(object));

                if (uri) {
                    tab->address = uri;

                    if (tab->owner->is_active_tab(tab)) {
                        tab->owner->update_address();
                    }
                }
            }), tab.get());

        g_signal_connect(
            tab->web_view, "notify::title",
            G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
                auto* tab = static_cast<TabState*>(data);
                const gchar* title =
                    webkit_web_view_get_title(tab->web_view);

                gtk_label_set_text(
                    GTK_LABEL(tab->tab_title_label),
                    title && *title ? title : "Nueva pestaña");
            }), tab.get());

        g_signal_connect(
            tab->web_view, "load-changed",
            G_CALLBACK(+[](WebKitWebView* view,
                           WebKitLoadEvent event,
                           gpointer data) {
                auto* tab = static_cast<TabState*>(data);

                if (event == WEBKIT_LOAD_STARTED) {
                    tab->last_http_warning_uri.clear();

                    if (tab->owner->is_active_tab(tab)) {
                        tab->owner->set_status("Cargando...");
                        tab->owner->update_security_indicator(view, true);
                    }
                } else if (event == WEBKIT_LOAD_FINISHED) {
                    const gchar* uri =
                        webkit_web_view_get_uri(view);

                    if (uri) {
                        tab->address = uri;
                    }

                    if (tab->owner->is_active_tab(tab)) {
                        tab->owner->update_address();
                        tab->owner->update_navigation_buttons();
                        tab->owner->update_security_indicator(view);
                        tab->owner->set_status("Página cargada");
                    }

                    // Aviso explicativo para conexiones HTTP sin cifrado TLS.
                    if (uri && tab->owner->is_active_tab(tab)) {
                        gchar* scheme = g_uri_parse_scheme(uri);

                        if (scheme &&
                            g_ascii_strcasecmp(scheme, "http") == 0 &&
                            tab->last_http_warning_uri != uri) {

                            tab->last_http_warning_uri = uri;

                            const std::string site =
                                permission_site_name(uri);

                            GtkWidget* dialog = gtk_message_dialog_new(
                                GTK_WINDOW(tab->owner->window),
                                GTK_DIALOG_MODAL,
                                GTK_MESSAGE_WARNING,
                                GTK_BUTTONS_CLOSE,
                                "🐢 BACUS SECURITY — PÁGINA NO SEGURA"
                            );

                            gtk_message_dialog_format_secondary_text(
                                GTK_MESSAGE_DIALOG(dialog),
                                "La página %s utiliza HTTP.\n\n"
                                "• La conexión no está cifrada mediante TLS.\n"
                                "• El navegador no recibe un certificado TLS "
                                "para verificar la identidad del sitio.\n"
                                "• La información intercambiada podría quedar "
                                "expuesta o ser modificada durante el tránsito.\n\n"
                                "Baco recomienda no introducir contraseñas "
                                "ni información privada en esta página.",
                                site.c_str()
                            );

                            gtk_window_set_title(
                                GTK_WINDOW(dialog),
                                "Bacus Security"
                            );

                            gtk_dialog_run(GTK_DIALOG(dialog));
                            gtk_widget_destroy(dialog);
                        }

                        g_free(scheme);
                    }
                }
            }), tab.get());

        g_signal_connect(
            tab->web_view, "load-failed",
            G_CALLBACK(+[](WebKitWebView*, WebKitLoadEvent,
                           const gchar*, GError* error,
                           gpointer data) -> gboolean {
                auto* tab = static_cast<TabState*>(data);

                if (error && tab->owner->is_active_tab(tab)) {
                    tab->owner->set_status(
                        std::string("Error de carga: ") +
                        error->message);
                }

                return FALSE;
            }), tab.get());


        // Centro inicial de permisos: autorización explícita por solicitud.
        g_signal_connect(
            tab->web_view, "permission-request",
            G_CALLBACK(+[](
                WebKitWebView* view,
                WebKitPermissionRequest* request,
                gpointer data
            ) -> gboolean {
                auto* tab = static_cast<TabState*>(data);

                std::string permission;

                if (WEBKIT_IS_GEOLOCATION_PERMISSION_REQUEST(request)) {
                    permission = "ubicación";
                } else if (WEBKIT_IS_USER_MEDIA_PERMISSION_REQUEST(request)) {
                    const gboolean audio =
                        webkit_user_media_permission_is_for_audio_device(
                            WEBKIT_USER_MEDIA_PERMISSION_REQUEST(request));

                    const gboolean video =
                        webkit_user_media_permission_is_for_video_device(
                            WEBKIT_USER_MEDIA_PERMISSION_REQUEST(request));

                    const gboolean display =
                        webkit_user_media_permission_is_for_display_device(
                            WEBKIT_USER_MEDIA_PERMISSION_REQUEST(request));

                    if (display) {
                        webkit_permission_request_deny(request);
                        tab->owner->set_status(
                            "Captura de pantalla bloqueada");
                        return TRUE;
                    }

                    if (audio && video) {
                        permission = "cámara y micrófono";
                    } else if (audio) {
                        permission = "micrófono";
                    } else if (video) {
                        permission = "cámara";
                    } else {
                        webkit_permission_request_deny(request);
                        return TRUE;
                    }
                } else if (
                    WEBKIT_IS_NOTIFICATION_PERMISSION_REQUEST(request)
                ) {
                    permission = "notificaciones";
                } else {
                    // Cualquier permiso desconocido se rechaza.
                    webkit_permission_request_deny(request);
                    tab->owner->set_status(
                        "Solicitud de permiso desconocida bloqueada");
                    return TRUE;
                }

                const gchar* uri = webkit_web_view_get_uri(view);
                const std::string site = permission_site_name(uri);

                GtkWidget* dialog = gtk_message_dialog_new(
                    GTK_WINDOW(tab->owner->window),
                    GTK_DIALOG_MODAL,
                    GTK_MESSAGE_QUESTION,
                    GTK_BUTTONS_NONE,
                    "Solicitud de permiso"
                );

                gtk_message_dialog_format_secondary_text(
                    GTK_MESSAGE_DIALOG(dialog),
                    "%s solicita acceso a: %s.\n\n"
                    "¿Querés permitirlo?",
                    site.c_str(),
                    permission.c_str()
                );

                gtk_dialog_add_button(
                    GTK_DIALOG(dialog),
                    "Bloquear",
                    GTK_RESPONSE_REJECT
                );

                gtk_dialog_add_button(
                    GTK_DIALOG(dialog),
                    "Permitir",
                    GTK_RESPONSE_ACCEPT
                );

                gtk_dialog_set_default_response(
                    GTK_DIALOG(dialog),
                    GTK_RESPONSE_REJECT
                );

                const gint response = gtk_dialog_run(
                    GTK_DIALOG(dialog)
                );

                gtk_widget_destroy(dialog);

                if (response == GTK_RESPONSE_ACCEPT) {
                    webkit_permission_request_allow(request);
                    tab->owner->set_status(
                        "Permiso concedido temporalmente");
                } else {
                    webkit_permission_request_deny(request);
                    tab->owner->set_status(
                        "Permiso bloqueado");
                }

                return TRUE;
            }),
            tab.get()
        );

        // Bacus Security: diagnóstico detallado de certificados TLS.
        // La política TLS permanece en WEBKIT_TLS_ERRORS_POLICY_FAIL.
        g_signal_connect(
            tab->web_view, "load-failed-with-tls-errors",
            G_CALLBACK(+[](
                WebKitWebView*,
                const gchar* failing_uri,
                GTlsCertificate* certificate,
                GTlsCertificateFlags errors,
                gpointer data
            ) -> gboolean {
                auto* tab = static_cast<TabState*>(data);

                const std::string site =
                    permission_site_name(failing_uri);

                std::ostringstream report;
                report << "Sitio: " << site << "\n\n";
                report << "MOTIVO DEL BLOQUEO\n";

                auto add_error = [&](GTlsCertificateFlags flag,
                                     const char* description) {
                    if (errors & flag) {
                        report << "• " << description << "\n";
                    }
                };

                add_error(G_TLS_CERTIFICATE_UNKNOWN_CA,
                    "La autoridad certificadora no es de confianza.");
                add_error(G_TLS_CERTIFICATE_BAD_IDENTITY,
                    "El certificado no corresponde al nombre del sitio.");
                add_error(G_TLS_CERTIFICATE_NOT_ACTIVATED,
                    "El certificado todavía no está vigente.");
                add_error(G_TLS_CERTIFICATE_EXPIRED,
                    "El certificado está vencido.");
                add_error(G_TLS_CERTIFICATE_REVOKED,
                    "El certificado fue revocado.");
                add_error(G_TLS_CERTIFICATE_INSECURE,
                    "El certificado utiliza parámetros criptográficos inseguros.");
                add_error(G_TLS_CERTIFICATE_GENERIC_ERROR,
                    "Se produjo otro error durante la validación.");

                if (errors == 0) {
                    report << "WebKit informó un error TLS sin proporcionar "
                              "banderas de validación.\n";
                }

                report << "\nDATOS DEL CERTIFICADO\n";

                if (!certificate) {
                    report << "El servidor no proporcionó un certificado "
                              "accesible.\n";
                } else {
                    gchar* subject =
                        g_tls_certificate_get_subject_name(certificate);
                    gchar* issuer =
                        g_tls_certificate_get_issuer_name(certificate);

                    report << "Titular: "
                           << (subject ? subject : "No disponible") << "\n";
                    report << "Emisor: "
                           << (issuer ? issuer : "No disponible") << "\n";

                    g_free(subject);
                    g_free(issuer);

                    auto add_date = [&](const char* label,
                                        GDateTime* date) {
                        report << label;

                        if (date) {
                            gchar* formatted = g_date_time_format(
                                date, "%Y-%m-%d %H:%M:%S %Z");
                            report << (formatted ? formatted : "No disponible");
                            g_free(formatted);
                            g_date_time_unref(date);
                        } else {
                            report << "No disponible";
                        }

                        report << "\n";
                    };

                    add_date("Válido desde: ",
                        g_tls_certificate_get_not_valid_before(certificate));
                    add_date("Válido hasta: ",
                        g_tls_certificate_get_not_valid_after(certificate));

                    GPtrArray* dns_names =
                        g_tls_certificate_get_dns_names(certificate);

                    report << "Nombres DNS: ";

                    if (dns_names && dns_names->len > 0) {
                        for (guint i = 0; i < dns_names->len; ++i) {
                            auto* name = static_cast<GBytes*>(
                                g_ptr_array_index(dns_names, i));

                            gsize length = 0;
                            const gchar* bytes = static_cast<const gchar*>(
                                g_bytes_get_data(name, &length));

                            if (i > 0) report << ", ";
                            report.write(bytes, length);
                        }
                    } else {
                        report << "No disponibles";
                    }

                    report << "\n";

                    if (dns_names) {
                        g_ptr_array_unref(dns_names);
                    }

                    GByteArray* der = nullptr;
                    g_object_get(
                        G_OBJECT(certificate),
                        "certificate", &der,
                        nullptr
                    );

                    report << "Huella SHA-256: ";

                    if (der && der->len > 0) {
                        gchar* fingerprint = g_compute_checksum_for_data(
                            G_CHECKSUM_SHA256,
                            der->data,
                            der->len
                        );

                        report << (fingerprint
                            ? fingerprint
                            : "No disponible");

                        g_free(fingerprint);
                    } else {
                        report << "No disponible";
                    }

                    report << "\n";

                    if (der) {
                        g_byte_array_unref(der);
                    }
                }

                report << "\nBacus Explorer bloqueó esta conexión. "
                          "No se puede ignorar este error desde este aviso.";

                tab->owner->set_status(
                    "Conexión bloqueada: error de certificado TLS");

                tab->owner->update_security_indicator(tab->web_view);

                GtkWidget* dialog = gtk_message_dialog_new(
                    GTK_WINDOW(tab->owner->window),
                    GTK_DIALOG_MODAL,
                    GTK_MESSAGE_WARNING,
                    GTK_BUTTONS_CLOSE,
                    "🐢 BACUS SECURITY — CONEXIÓN BLOQUEADA"
                );

                gtk_message_dialog_format_secondary_text(
                    GTK_MESSAGE_DIALOG(dialog),
                    "%s",
                    report.str().c_str()
                );

                gtk_window_set_title(
                    GTK_WINDOW(dialog),
                    "Bacus Security"
                );

                gtk_window_set_default_size(
                    GTK_WINDOW(dialog), 540, 420);

                gtk_dialog_run(GTK_DIALOG(dialog));
                gtk_widget_destroy(dialog);

                return TRUE;
            }),
            tab.get()
        );

        tab->tab_label = gtk_box_new(
            GTK_ORIENTATION_HORIZONTAL, 5);

        tab->tab_title_label = gtk_label_new("Nueva pestaña");

        gtk_box_pack_start(
            GTK_BOX(tab->tab_label),
            tab->tab_title_label,
            TRUE, TRUE, 0);

        GtkWidget* close_button = gtk_button_new_with_label("×");

        gtk_widget_set_tooltip_text(
            close_button, "Cerrar esta pestaña");

        gtk_button_set_relief(
            GTK_BUTTON(close_button), GTK_RELIEF_NONE);

        gtk_widget_set_focus_on_click(close_button, FALSE);

        gtk_box_pack_start(
            GTK_BOX(tab->tab_label),
            close_button,
            FALSE, FALSE, 0);

        g_signal_connect(
            close_button, "clicked",
            G_CALLBACK(+[](GtkButton*, gpointer data) {
                auto* tab = static_cast<TabState*>(data);
                tab->owner->close_tab(tab);
            }), tab.get());

        const int index = gtk_notebook_append_page(
            GTK_NOTEBOOK(notebook),
            tab->page,
            tab->tab_label
        );

        gtk_widget_show_all(tab->tab_label);

        tabs.push_back(tab);

        gtk_widget_show_all(tab->page);

        gtk_notebook_set_current_page(
            GTK_NOTEBOOK(notebook), index);

        navigate_to(tab, initial_uri);
    }
};

BrowserWindow::BrowserWindow(GtkApplication* application, bool open_homepage)
    : impl_(std::make_unique<Impl>(application, open_homepage)) {}

BrowserWindow::~BrowserWindow() = default;

void BrowserWindow::show() {
    gtk_widget_show_all(impl_->window);
}

} // namespace bacus::app

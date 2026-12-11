#include "adblock.hpp"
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
#include <ctime>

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
        query.c_str(), nullptr, FALSE
    );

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

    const auto last = input.find_last_not_of(" \t\n\r");
    const std::string value = input.substr(
        first, last - first + 1
    );

    if (value == "about:home") {
        return "about:newtab";
    }

    if (value.rfind("about:", 0) == 0) {
        return value;
    }

    if (value == "localhost" ||
        value.rfind("localhost:", 0) == 0 ||
        value.rfind("localhost/", 0) == 0) {
        return "http://" + value;
    }

    if (value.find("://") != std::string::npos ||
        value.rfind("mailto:", 0) == 0 ||
        value.rfind("file:", 0) == 0 ||
        value.rfind("data:", 0) == 0) {
        return value;
    }

    if (value.find_first_of(" \t\n") != std::string::npos) {
        return make_search_url(value);
    }

    if (value.find('.') != std::string::npos) {
        return "https://" + value;
    }

    return make_search_url(value);
}

std::string permission_site_name(const gchar* uri) {
    if (!uri || !*uri) {
        return "este sitio";
    }

    GError* error = nullptr;
    GUri* parsed = g_uri_parse(
        uri, G_URI_FLAGS_NONE, &error
    );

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
    GtkWidget* menu_button = nullptr;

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

        std::string error_message;// ============================================================
// PARTE 3 DE 4 — HISTORIAL DE NAVEGACIÓN
// ============================================================

namespace {

std::string get_history_file_path()
{
    gchar* directory = g_build_filename(
        g_get_user_data_dir(),
        "bacus-explorer",
        nullptr
    );

    g_mkdir_with_parents(directory, 0700);

    gchar* path = g_build_filename(
        directory,
        "history.ini",
        nullptr
    );

    std::string result(path);

    g_free(directory);
    g_free(path);

    return result;
}

GKeyFile* load_history_file()
{
    GKeyFile* key_file = g_key_file_new();

    const std::string path = get_history_file_path();

    GError* error = nullptr;

    if (!g_key_file_load_from_file(
            key_file,
            path.c_str(),
            G_KEY_FILE_NONE,
            &error)) {
        if (error)
            g_error_free(error);
    }

    return key_file;
}

bool save_history_file(GKeyFile* key_file)
{
    if (!key_file)
        return false;

    GError* error = nullptr;
    gsize length = 0;

    gchar* contents = g_key_file_to_data(
        key_file,
        &length,
        &error
    );

    if (!contents) {
        if (error)
            g_error_free(error);

        return false;
    }

    const std::string path = get_history_file_path();

    const gboolean saved = g_file_set_contents(
        path.c_str(),
        contents,
        static_cast<gssize>(length),
        &error
    );

    g_free(contents);

    if (error)
        g_error_free(error);

    return saved;
}

}

// ------------------------------------------------------------
// REGISTRAR UNA PÁGINA
// ------------------------------------------------------------

void BrowserWindow::Impl::record_history(
    const std::string& uri,
    const std::string& title
)
{
    if (uri.empty())
        return;

    if (uri.rfind("http://", 0) != 0 &&
        uri.rfind("https://", 0) != 0) {
        return;
    }

    GKeyFile* history = load_history_file();

    const gint64 timestamp = g_get_real_time() / G_USEC_PER_SEC;

    const std::string group =
        "visit-" + std::to_string(timestamp) + "-" +
        std::to_string(g_random_int());

    g_key_file_set_string(
        history,
        group.c_str(),
        "uri",
        uri.c_str()
    );

    g_key_file_set_string(
        history,
        group.c_str(),
        "title",
        title.empty() ? uri.c_str() : title.c_str()
    );

    g_key_file_set_int64(
        history,
        group.c_str(),
        "timestamp",
        timestamp
    );

    save_history_file(history);

    g_key_file_unref(history);
}

// ------------------------------------------------------------
// BORRAR EL HISTORIAL
// ------------------------------------------------------------

void BrowserWindow::Impl::clear_history()
{
    GKeyFile* history = g_key_file_new();

    save_history_file(history);

    g_key_file_unref(history);

    set_status("Historial borrado");
}

// ------------------------------------------------------------
// MOSTRAR EL HISTORIAL
// ------------------------------------------------------------

void BrowserWindow::Impl::show_history()
{
    GtkWidget* dialog = gtk_dialog_new_with_buttons(
        "Historial de Bacus Explorer",
        GTK_WINDOW(window),
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "Borrar historial",
        1,
        "Cerrar",
        GTK_RESPONSE_CLOSE,
        nullptr
    );

    gtk_window_set_default_size(
        GTK_WINDOW(dialog),
        750,
        480
    );

    GtkWidget* content = gtk_dialog_get_content_area(
        GTK_DIALOG(dialog)
    );

    GtkWidget* scrolled = gtk_scrolled_window_new(
        nullptr,
        nullptr
    );

    gtk_scrolled_window_set_policy(
        GTK_SCROLLED_WINDOW(scrolled),
        GTK_POLICY_AUTOMATIC,
        GTK_POLICY_AUTOMATIC
    );

    gtk_box_pack_start(
        GTK_BOX(content),
        scrolled,
        TRUE,
        TRUE,
        8
    );

    enum {
        COLUMN_TITLE,
        COLUMN_URI,
        COLUMN_TIMESTAMP,
        COLUMN_COUNT
    };

    GtkListStore* store = gtk_list_store_new(
        COLUMN_COUNT,
        G_TYPE_STRING,
        G_TYPE_STRING,
        G_TYPE_STRING
    );

    GKeyFile* history = load_history_file();

    gsize group_count = 0;

    gchar** groups = g_key_file_get_groups(
        history,
        &group_count
    );

    for (gsize i = 0; i < group_count; ++i) {
        GError* error = nullptr;

        gchar* uri = g_key_file_get_string(
            history,
            groups[i],
            "uri",
            &error
        );

        if (error) {
            g_error_free(error);
            error = nullptr;
        }

        gchar* title = g_key_file_get_string(
            history,
            groups[i],
            "title",
            &error
        );

        if (error) {
            g_error_free(error);
            error = nullptr;
        }

        const gint64 timestamp = g_key_file_get_int64(
            history,
            groups[i],
            "timestamp",
            &error
        );

        if (error) {
            g_error_free(error);
            error = nullptr;
        }

        if (uri && *uri) {
            gchar* date = g_strdup("");

            if (timestamp > 0) {
                const time_t raw_time =
                    static_cast<time_t>(timestamp);

                struct tm time_info {};

                localtime_r(&raw_time, &time_info);

                g_free(date);

                date = g_strdup_printf(
                    "%02d/%02d/%04d %02d:%02d",
                    time_info.tm_mday,
                    time_info.tm_mon + 1,
                    time_info.tm_year + 1900,
                    time_info.tm_hour,
                    time_info.tm_min
                );
            }

            GtkTreeIter iter;

            gtk_list_store_append(store, &iter);

            gtk_list_store_set(
                store,
                &iter,
                COLUMN_TITLE,
                title && *title ? title : uri,
                COLUMN_URI,
                uri,
                COLUMN_TIMESTAMP,
                date,
                -1
            );

            g_free(date);
        }

        g_free(uri);
        g_free(title);
    }

    g_strfreev(groups);
    g_key_file_unref(history);

    GtkWidget* tree = gtk_tree_view_new_with_model(
        GTK_TREE_MODEL(store)
    );

    GtkCellRenderer* title_renderer =
        gtk_cell_renderer_text_new();

    GtkTreeViewColumn* title_column =
        gtk_tree_view_column_new_with_attributes(
            "Página",
            title_renderer,
            "text",
            COLUMN_TITLE,
            nullptr
        );

    gtk_tree_view_column_set_expand(
        title_column,
        TRUE
    );

    gtk_tree_view_append_column(
        GTK_TREE_VIEW(tree),
        title_column
    );

    GtkCellRenderer* uri_renderer =
        gtk_cell_renderer_text_new();

    GtkTreeViewColumn* uri_column =
        gtk_tree_view_column_new_with_attributes(
            "Dirección",
            uri_renderer,
            "text",
            COLUMN_URI,
            nullptr
        );

    gtk_tree_view_column_set_expand(
        uri_column,
        TRUE
    );

    gtk_tree_view_append_column(
        GTK_TREE_VIEW(tree),
        uri_column
    );

    GtkCellRenderer* date_renderer =
        gtk_cell_renderer_text_new();

    GtkTreeViewColumn* date_column =
        gtk_tree_view_column_new_with_attributes(
            "Fecha",
            date_renderer,
            "text",
            COLUMN_TIMESTAMP,
            nullptr
        );

    gtk_tree_view_append_column(
        GTK_TREE_VIEW(tree),
        date_column
    );

    gtk_container_add(
        GTK_CONTAINER(scrolled),
        tree
    );

    struct HistoryDialogData {
        BrowserWindow::Impl* browser;
        GtkWidget* dialog;
        GtkListStore* store;
    };

    auto* data = new HistoryDialogData {
        this,
        dialog,
        store
    };

    g_signal_connect(
        tree,
        "row-activated",
        G_CALLBACK(+[](
            GtkTreeView* view,
            GtkTreePath* path,
            GtkTreeViewColumn*,
            gpointer user_data
        ) {
            auto* data =
                static_cast<HistoryDialogData*>(user_data);

            GtkTreeModel* model =
                gtk_tree_view_get_model(view);

            GtkTreeIter iter;

            if (!gtk_tree_model_get_iter(
                    model,
                    &iter,
                    path)) {
                return;
            }

            gchar* uri = nullptr;

            gtk_tree_model_get(
                model,
                &iter,
                COLUMN_URI,
                &uri,
                -1
            );

            if (uri && *uri) {
                data->browser->navigate_to(uri);

                gtk_widget_destroy(data->dialog);
            }

            g_free(uri);
        }),
        data
    );

    g_signal_connect(
        dialog,
        "response",
        G_CALLBACK(+[](
            GtkDialog* dialog,
            gint response,
            gpointer user_data
        ) {
            auto* data =
                static_cast<HistoryDialogData*>(user_data);

            if (response == 1) {
                GtkWidget* confirm =
                    gtk_message_dialog_new(
                        GTK_WINDOW(dialog),
                        GTK_DIALOG_MODAL,
                        GTK_MESSAGE_WARNING,
                        GTK_BUTTONS_YES_NO,
                        "¿Borrar todo el historial?"
                    );

                const gint answer = gtk_dialog_run(
                    GTK_DIALOG(confirm)
                );

                gtk_widget_destroy(confirm);

                if (answer == GTK_RESPONSE_YES) {
                    data->browser->clear_history();

                    gtk_list_store_clear(data->store);
                }

                return;
            }

            gtk_widget_destroy(GTK_WIDGET(dialog));
        }),
        data
    );

    g_signal_connect(
        dialog,
        "destroy",
        G_CALLBACK(+[](GtkWidget*, gpointer user_data) {
            auto* data =
                static_cast<HistoryDialogData*>(user_data);

            g_object_unref(data->store);

            delete data;
        }),
        data
    );

    g_object_unref(store);

    gtk_widget_show_all(dialog);
}
    };

    std::vector<std::shared_ptr<TabState>> tabs;
    std::vector<std::shared_ptr<DownloadState>> downloads;

    WebKitWebContext* download_context = nullptr;

    std::unique_ptr<BacusLocation> bacus_location;

    gulong download_started_handler = 0;
    guint download_speed_timer_id = 0;

    explicit Impl(
        GtkApplication* application,
        bool open_homepage
    );

    ~Impl();

    std::shared_ptr<TabState> current_tab();

    bool is_active_tab(const TabState* tab);

    void set_status(const std::string& message);

    void update_security_indicator(
        WebKitWebView* view,
        bool loading = false
    );

    void update_download_status();

    void update_address();

    void update_navigation_buttons();

    void update_tab_title(
        const std::shared_ptr<TabState>& tab
    );

    void show_internal_page(
        const std::shared_ptr<TabState>& tab,
        const std::string& uri
    );

    void navigate_to(
        const std::shared_ptr<TabState>& tab,
        const std::string& destination
    );

    void navigate();

    void close_tab(TabState* target);

    void add_tab(
        const std::string& initial_uri = "about:newtab"
    );

    // Funciones nuevas del menú y del historial.
    void show_main_menu();

    void show_history();

    void record_history(
        const std::string& uri,
        const std::string& title
    );

    void clear_history();

    void create_toolbar(GtkWidget* root);
};BrowserWindow::Impl::Impl(GtkApplication* application, bool open_homepage)
{
    window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(window), "Bacus Explorer");
    gtk_window_set_default_size(GTK_WINDOW(window), 1100, 720);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);

    GtkWidget* root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), root);

    create_toolbar(root);

    notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(notebook), TRUE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(notebook), FALSE);
    gtk_box_pack_start(GTK_BOX(root), notebook, TRUE, TRUE, 0);

    status_label = gtk_label_new("Bacus Explorer");
    gtk_widget_set_halign(status_label, GTK_ALIGN_START);
    gtk_widget_set_margin_start(status_label, 8);
    gtk_widget_set_margin_top(status_label, 4);
    gtk_widget_set_margin_bottom(status_label, 4);
    gtk_box_pack_end(GTK_BOX(root), status_label, FALSE, FALSE, 0);

    g_signal_connect(
        notebook,
        "switch-page",
        G_CALLBACK(+[](GtkNotebook*, GtkWidget*, guint, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->update_address();
            self->update_navigation_buttons();
            self->update_security_indicator();
        }),
        this
    );

    download_context = webkit_web_context_get_default();

    g_signal_connect(
        download_context,
        "download-started",
        G_CALLBACK(+[](WebKitWebContext*, WebKitDownload* download, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            if (!self)
                return;

            self->downloads.push_back(download);
            g_object_ref(download);

            self->update_download_status();
        }),
        this
    );

    bacus_location = std::make_unique<BacusLocation>();

    if (open_homepage)
        add_tab(get_homepage());
    else
        add_tab("about:blank");

    gtk_widget_show_all(window);
}

BrowserWindow::Impl::~Impl()
{
    if (download_timer_id != 0) {
        g_source_remove(download_timer_id);
        download_timer_id = 0;
    }

    for (auto* download : downloads) {
        if (download)
            g_object_unref(download);
    }

    downloads.clear();
}

std::shared_ptr<BrowserWindow::Impl::TabState>
BrowserWindow::Impl::current_tab()
{
    if (!notebook)
        return nullptr;

    const int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(notebook));

    if (page < 0 || static_cast<size_t>(page) >= tabs.size())
        return nullptr;

    return tabs[static_cast<size_t>(page)];
}

bool BrowserWindow::Impl::is_active_tab(
    const std::shared_ptr<TabState>& tab
) const
{
    return tab && current_tab() == tab;
}

void BrowserWindow::Impl::set_status(const std::string& message)
{
    if (status_label)
        gtk_label_set_text(GTK_LABEL(status_label), message.c_str());
}

void BrowserWindow::Impl::update_address()
{
    auto tab = current_tab();

    if (!tab || !address_entry)
        return;

    const std::string address = tab->address.empty()
        ? "about:blank"
        : tab->address;

    gtk_entry_set_text(GTK_ENTRY(address_entry), address.c_str());
}

void BrowserWindow::Impl::update_navigation_buttons()
{
    auto tab = current_tab();

    if (!tab || !tab->webview)
        return;

    gtk_widget_set_sensitive(
        back_button,
        webkit_web_view_can_go_back(tab->webview)
    );

    gtk_widget_set_sensitive(
        forward_button,
        webkit_web_view_can_go_forward(tab->webview)
    );
}

void BrowserWindow::Impl::update_tab_title(
    const std::shared_ptr<TabState>& tab
)
{
    if (!tab || !tab->webview)
        return;

    const gchar* title = webkit_web_view_get_title(tab->webview);

    tab->title = title && *title
        ? title
        : "Nueva pestaña";

    if (tab->tab_label)
        gtk_label_set_text(GTK_LABEL(tab->tab_label), tab->title.c_str());
}

void BrowserWindow::Impl::update_security_indicator()
{
    auto tab = current_tab();

    if (!tab || !security_label)
        return;

    const gchar* uri = tab->webview
        ? webkit_web_view_get_uri(tab->webview)
        : nullptr;

    if (!uri) {
        gtk_label_set_text(GTK_LABEL(security_label), "○");
        return;
    }

    if (g_str_has_prefix(uri, "https://"))
        gtk_label_set_text(GTK_LABEL(security_label), "🔒 HTTPS");
    else if (g_str_has_prefix(uri, "http://"))
        gtk_label_set_text(GTK_LABEL(security_label), "⚠ HTTP");
    else
        gtk_label_set_text(GTK_LABEL(security_label), "Bacus");
}

void BrowserWindow::Impl::update_download_status()
{
    if (!status_label)
        return;

    if (downloads.empty()) {
        set_status("Bacus Explorer");
        return;
    }

    std::size_t active = 0;

    for (auto* download : downloads) {
        if (download &&
            !webkit_download_get_estimated_progress(download) == 1.0) {
            ++active;
        }
    }

    if (active > 0) {
        set_status("Descargas activas");
    }
}

void BrowserWindow::Impl::create_toolbar(GtkWidget* root)
{
    GtkWidget* toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);

    gtk_widget_set_margin_start(toolbar, 7);
    gtk_widget_set_margin_end(toolbar, 7);
    gtk_widget_set_margin_top(toolbar, 7);
    gtk_widget_set_margin_bottom(toolbar, 7);

    gtk_box_pack_start(GTK_BOX(root), toolbar, FALSE, FALSE, 0);

    back_button = gtk_button_new_with_label("←");
    forward_button = gtk_button_new_with_label("→");
    reload_button = gtk_button_new_with_label("⟳");

    gtk_widget_set_tooltip_text(back_button, "Atrás");
    gtk_widget_set_tooltip_text(forward_button, "Adelante");
    gtk_widget_set_tooltip_text(reload_button, "Recargar");

    gtk_box_pack_start(GTK_BOX(toolbar), back_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), forward_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), reload_button, FALSE, FALSE, 0);

    security_label = gtk_label_new("Bacus");

    gtk_box_pack_start(
        GTK_BOX(toolbar),
        security_label,
        FALSE,
        FALSE,
        4
    );

    address_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(
        GTK_ENTRY(address_entry),
        "Buscar o escribir una dirección"
    );

    gtk_widget_set_hexpand(address_entry, TRUE);

    gtk_box_pack_start(
        GTK_BOX(toolbar),
        address_entry,
        TRUE,
        TRUE,
        3
    );

    GtkWidget* go_button = gtk_button_new_with_label("Ir");
    gtk_box_pack_start(GTK_BOX(toolbar), go_button, FALSE, FALSE, 0);

    GtkWidget* new_tab_button = gtk_button_new_with_label("+");
    gtk_widget_set_tooltip_text(new_tab_button, "Nueva pestaña");

    gtk_box_pack_start(
        GTK_BOX(toolbar),
        new_tab_button,
        FALSE,
        FALSE,
        0
    );

    GtkWidget* menu_button = gtk_button_new_with_label("⋮");
    gtk_widget_set_tooltip_text(menu_button, "Menú de Bacus Explorer");

    gtk_box_pack_start(
        GTK_BOX(toolbar),
        menu_button,
        FALSE,
        FALSE,
        0
    );

    g_signal_connect(back_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            auto tab = self->current_tab();

            if (tab && tab->webview)
                webkit_web_view_go_back(tab->webview);
        }), this);

    g_signal_connect(forward_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            auto tab = self->current_tab();

            if (tab && tab->webview)
                webkit_web_view_go_forward(tab->webview);
        }), this);

    g_signal_connect(reload_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            auto tab = self->current_tab();

            if (tab && tab->webview)
                webkit_web_view_reload(tab->webview);
        }), this);

    g_signal_connect(go_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->navigate();
        }), this);

    g_signal_connect(address_entry, "activate",
        G_CALLBACK(+[](GtkEntry*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->navigate();
        }), this);

    g_signal_connect(new_tab_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->add_tab("about:blank");
        }), this);

    g_signal_connect(menu_button, "clicked",
        G_CALLBACK(+[](GtkButton*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->show_main_menu();
        }), this);
}

void BrowserWindow::Impl::show_main_menu()
{
    GtkWidget* menu = gtk_menu_new();

    auto add_item = [this, menu](
        const char* label,
        void (*callback)(BrowserWindow::Impl*)
    ) {
        GtkWidget* item = gtk_menu_item_new_with_label(label);

        g_signal_connect(
            item,
            "activate",
            G_CALLBACK(+[](GtkMenuItem* item, gpointer data) {
                auto* pair = static_cast<std::pair<
                    BrowserWindow::Impl*,
                    void (*)(BrowserWindow::Impl*)
                >*>(data);

                if (pair && pair->second)
                    pair->second(pair->first);

                delete pair;
            }),
            new std::pair<BrowserWindow::Impl*, void (*)()>(
                this,
                nullptr
            )
        );

        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    };

    GtkWidget* new_tab = gtk_menu_item_new_with_label("Nueva pestaña");
    GtkWidget* history = gtk_menu_item_new_with_label("Historial");
    GtkWidget* downloads_item = gtk_menu_item_new_with_label("Descargas");
    GtkWidget* preferences_item = gtk_menu_item_new_with_label("Preferencias");
    GtkWidget* close_tab = gtk_menu_item_new_with_label("Cerrar pestaña");

    gtk_menu_shell_append(GTK_MENU_SHELL(menu), new_tab);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), history);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), downloads_item);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), preferences_item);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), close_tab);

    g_signal_connect(new_tab, "activate",
        G_CALLBACK(+[](GtkMenuItem*, gpointer data) {
            static_cast<BrowserWindow::Impl*>(data)->add_tab("about:blank");
        }), this);

    g_signal_connect(history, "activate",
        G_CALLBACK(+[](GtkMenuItem*, gpointer data) {
            static_cast<BrowserWindow::Impl*>(data)->show_history();
        }), this);

    g_signal_connect(downloads_item, "activate",
        G_CALLBACK(+[](GtkMenuItem*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);

            if (self->downloads_window)
                self->downloads_window->show();
        }), this);

    g_signal_connect(preferences_item, "activate",
        G_CALLBACK(+[](GtkMenuItem*, gpointer data) {
            auto* self = static_cast<BrowserWindow::Impl*>(data);
            self->set_status("Preferencias: abrir desde la configuración.");
        }), this);

    g_signal_connect(close_tab, "activate",
        G_CALLBACK(+[](GtkMenuItem*, gpointer data) {
            static_cast<BrowserWindow::Impl*>(data)->close_tab();
        }), this);

    gtk_widget_show_all(menu);
    gtk_menu_popup_at_widget(
        GTK_MENU(menu),
        window,
        GDK_GRAVITY_SOUTH_EAST,
        GDK_GRAVITY_NORTH_EAST,
        nullptr
    );
}// ============================================================
// PARTE 4 DE 4 — NAVEGACIÓN Y PESTAÑAS
// ============================================================

void BrowserWindow::Impl::navigate()
{
    if (!address_entry)
        return;

    const gchar* text =
        gtk_entry_get_text(GTK_ENTRY(address_entry));

    if (!text || !*text)
        return;

    navigate_to(text);
}

void BrowserWindow::Impl::navigate_to(const std::string& address)
{
    auto tab = current_tab();

    if (!tab || !tab->webview)
        return;

    const std::string uri = normalize_address(address);

    if (uri.empty())
        return;

    tab->address = uri;

    webkit_web_view_load_uri(
        tab->webview,
        uri.c_str()
    );

    update_address();
    set_status("Cargando...");
}

void BrowserWindow::Impl::navigate(const std::string& address)
{
    navigate_to(address);
}

void BrowserWindow::Impl::show_internal_page(
    const std::shared_ptr<TabState>& tab,
    const std::string& page
)
{
    if (!tab || !tab->webview)
        return;

    const std::string html =
        get_internal_page_html(page);

    webkit_web_view_load_html(
        tab->webview,
        html.c_str(),
        nullptr
    );
}

void BrowserWindow::Impl::close_tab()
{
    const int page = gtk_notebook_get_current_page(
        GTK_NOTEBOOK(notebook)
    );

    if (page < 0)
        return;

    if (tabs.size() <= 1) {
        auto tab = current_tab();

        if (tab && tab->webview)
            webkit_web_view_load_uri(
                tab->webview,
                "about:blank"
            );

        return;
    }

    gtk_notebook_remove_page(
        GTK_NOTEBOOK(notebook),
        page
    );

    if (static_cast<size_t>(page) < tabs.size())
        tabs.erase(tabs.begin() + page);

    update_address();
    update_navigation_buttons();
    update_security_indicator();
}

void BrowserWindow::Impl::add_tab(const std::string& address)
{
    auto tab = std::make_shared<TabState>();

    tab->owner = this;

    WebKitWebContext* context =
        webkit_web_context_get_default();

    WebKitWebView* webview =
        WEBKIT_WEB_VIEW(
            webkit_web_view_new_with_context(context)
        );

    tab->webview = webview;

    WebKitSettings* settings =
        webkit_web_view_get_settings(webview);

    webkit_settings_set_user_agent_with_application_details(
        settings,
        "BacusExplorer",
        BACUS_EXPLORER_VERSION
    );

    gtk_widget_set_hexpand(GTK_WIDGET(webview), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(webview), TRUE);

    GtkWidget* page = gtk_box_new(
        GTK_ORIENTATION_VERTICAL,
        0
    );

    gtk_box_pack_start(
        GTK_BOX(page),
        GTK_WIDGET(webview),
        TRUE,
        TRUE,
        0
    );

    tab->page = page;

    GtkWidget* tab_header = gtk_box_new(
        GTK_ORIENTATION_HORIZONTAL,
        5
    );

    tab->tab_label = gtk_label_new("Nueva pestaña");

    GtkWidget* close_button =
        gtk_button_new_with_label("×");

    gtk_button_set_relief(
        GTK_BUTTON(close_button),
        GTK_RELIEF_NONE
    );

    gtk_box_pack_start(
        GTK_BOX(tab_header),
        tab->tab_label,
        TRUE,
        TRUE,
        0
    );

    gtk_box_pack_start(
        GTK_BOX(tab_header),
        close_button,
        FALSE,
        FALSE,
        0
    );

    tab->internal_page = false;

    const int page_number = gtk_notebook_append_page(
        GTK_NOTEBOOK(notebook),
        page,
        tab_header
    );

    tabs.push_back(tab);

    g_signal_connect(
        close_button,
        "clicked",
        G_CALLBACK(+[](
            GtkButton*,
            gpointer data
        ) {
            auto* tab = static_cast<TabState*>(data);

            if (tab && tab->owner) {
                const int page =
                    gtk_notebook_page_num(
                        GTK_NOTEBOOK(tab->owner->notebook),
                        tab->page
                    );

                if (page >= 0) {
                    gtk_notebook_set_current_page(
                        GTK_NOTEBOOK(tab->owner->notebook),
                        page
                    );

                    tab->owner->close_tab();
                }
            }
        }),
        tab.get()
    );

    g_signal_connect(
        webview,
        "notify::uri",
        G_CALLBACK(+[](
            GObject* object,
            GParamSpec*,
            gpointer data
        ) {
            auto* tab = static_cast<TabState*>(data);

            if (!tab || !tab->owner)
                return;

            const gchar* uri =
                webkit_web_view_get_uri(
                    WEBKIT_WEB_VIEW(object)
                );

            tab->address = uri ? uri : "";

            if (tab->owner->is_active_tab(
                    tab->owner->current_tab())) {
                tab->owner->update_address();
                tab->owner->update_security_indicator();
            }
        }),
        tab.get()
    );

    g_signal_connect(
        webview,
        "notify::title",
        G_CALLBACK(+[](
            GObject*,
            GParamSpec*,
            gpointer data
        ) {
            auto* tab = static_cast<TabState*>(data);

            if (!tab || !tab->owner)
                return;

            auto owner = tab->owner;

            for (const auto& current : owner->tabs) {
                if (current.get() == tab) {
                    owner->update_tab_title(current);
                    break;
                }
            }
        }),
        tab.get()
    );

    g_signal_connect(
        webview,
        "load-changed",
        G_CALLBACK(+[](
            WebKitWebView* view,
            WebKitLoadEvent event,
            gpointer data
        ) {
            auto* tab = static_cast<TabState*>(data);

            if (!tab || !tab->owner)
                return;

            auto* owner = tab->owner;

            if (event == WEBKIT_LOAD_STARTED) {
                if (owner->is_active_tab(owner->current_tab()))
                    owner->set_status("Cargando...");
            }

            if (event == WEBKIT_LOAD_FINISHED) {
                const gchar* uri =
                    webkit_web_view_get_uri(view);

                const gchar* title =
                    webkit_web_view_get_title(view);

                if (uri) {
                    tab->address = uri;

                    owner->record_history(
                        uri,
                        title ? title : uri
                    );
                }

                for (const auto& current : owner->tabs) {
                    if (current.get() == tab) {
                        owner->update_tab_title(current);
                        break;
                    }
                }

                if (owner->is_active_tab(owner->current_tab())) {
                    owner->update_address();
                    owner->update_navigation_buttons();
                    owner->update_security_indicator();
                    owner->set_status("Listo");
                }
            }
        }),
        tab.get()
    );

    g_signal_connect(
        webview,
        "load-failed",
        G_CALLBACK(+[](
            WebKitWebView*,
            WebKitLoadEvent,
            const gchar* failing_uri,
            GError* error,
            gpointer data
        ) -> gboolean {
            auto* tab = static_cast<TabState*>(data);

            if (!tab || !tab->owner)
                return FALSE;

            if (tab->owner->is_active_tab(
                    tab->owner->current_tab())) {
                std::string message = "Error de navegación";

                if (error && error->message)
                    message += ": " + std::string(error->message);

                tab->owner->set_status(message);
            }

            return FALSE;
        }),
        tab.get()
    );

    gtk_widget_show_all(page);
    gtk_widget_show_all(tab_header);

    gtk_notebook_set_current_page(
        GTK_NOTEBOOK(notebook),
        page_number
    );

    if (address.empty() || address == "about:blank") {
        webkit_web_view_load_uri(
            webview,
            "about:blank"
        );
    } else {
        webkit_web_view_load_uri(
            webview,
            normalize_address(address).c_str()
        );
    }

    update_address();
    update_navigation_buttons();
    update_security_indicator();
}

// ============================================================
// MÉTODOS PÚBLICOS
// ============================================================

BrowserWindow::BrowserWindow(
    GtkApplication* application,
    bool open_homepage
)
    : impl_(std::make_unique<Impl>(
        application,
        open_homepage
    ))
{
}

BrowserWindow::~BrowserWindow() = default;

void BrowserWindow::show()
{
    if (impl_ && impl_->window)
        gtk_widget_show_all(impl_->window);
}

} // namespace bacus::app

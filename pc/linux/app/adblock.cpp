
#include <webkit2/webkit2.h>
#include <glib.h>
#include <glib/gstdio.h>

#include <iostream>
#include <memory>
#include <string>
#include <cerrno>
#include <cstring>

namespace BacusAdBlock {

constexpr const char* FILTER_ID = "bacus_adblock_rules";

struct CompileData {
    WebKitUserContentManager* manager;
};

// Callback de compilación
static void on_filter_compiled(
    GObject* source_object,
    GAsyncResult* result,
    gpointer user_data
) {
    std::unique_ptr<CompileData> data(
        static_cast<CompileData*>(user_data)
    );

    auto* store =
        WEBKIT_USER_CONTENT_FILTER_STORE(source_object);

    GError* error = nullptr;

    WebKitUserContentFilter* filter =
        webkit_user_content_filter_store_save_finish(
            store,
            result,
            &error
        );

    if (error != nullptr) {
        std::cerr
            << "[Bacus AdBlock] Error de compilación: "
            << error->message << std::endl;

        g_error_free(error);
        g_object_unref(data->manager);
        return;
    }

    if (filter == nullptr) {
        std::cerr
            << "[Bacus AdBlock] No se obtuvo ningún filtro."
            << std::endl;

        g_object_unref(data->manager);
        return;
    }

    // Incorporar el filtro al gestor de contenido
    gboolean added =
        webkit_user_content_manager_add_filter(
            data->manager,
            filter
        );

    if (added) {
        std::cout
            << "[Bacus AdBlock] Filtro activado correctamente."
            << std::endl;
    } else {
        std::cerr
            << "[Bacus AdBlock] No se pudo añadir el filtro."
            << std::endl;
    }

    webkit_user_content_filter_unref(filter);
    g_object_unref(data->manager);
}


// Activar AdBlock
bool activate(
    WebKitWebView* webview,
    const std::string& json_path
) {
    if (webview == nullptr) {
        std::cerr
            << "[Bacus AdBlock] WebView inválido."
            << std::endl;
        return false;
    }

    // Obtener gestor de contenido y conservar su referencia
    WebKitUserContentManager* manager =
        webkit_web_view_get_user_content_manager(webview);

    if (manager == nullptr) {
        std::cerr
            << "[Bacus AdBlock] Gestor de contenido no disponible."
            << std::endl;
        return false;
    }

    g_object_ref(manager);

    // Preparar directorio de caché
    std::string cache_dir =
        std::string(g_get_user_cache_dir()) +
        "/bacus-explorer/adblock";

    if (g_mkdir_with_parents(cache_dir.c_str(), 0700) != 0) {
        std::cerr
            << "[Bacus AdBlock] No se pudo crear la caché: "
            << std::strerror(errno)
            << std::endl;

        g_object_unref(manager);
        return false;
    }

    // Crear almacén de filtros
    WebKitUserContentFilterStore* store =
        webkit_user_content_filter_store_new(
            cache_dir.c_str()
        );

    if (store == nullptr) {
        std::cerr
            << "[Bacus AdBlock] No se pudo crear el almacén."
            << std::endl;

        g_object_unref(manager);
        return false;
    }

    // Leer reglas JSON
    gchar* contents = nullptr;
    gsize length = 0;
    GError* error = nullptr;

    if (!g_file_get_contents(
            json_path.c_str(),
            &contents,
            &length,
            &error
        )) {

        std::cerr
            << "[Bacus AdBlock] Error leyendo reglas: "
            << error->message
            << std::endl;

        g_error_free(error);
        g_object_unref(store);
        g_object_unref(manager);
        return false;
    }

    if (length == 0) {
        std::cerr
            << "[Bacus AdBlock] El archivo de reglas está vacío."
            << std::endl;

        g_free(contents);
        g_object_unref(store);
        g_object_unref(manager);
        return false;
    }

    // Crear bytes para WebKit
    GBytes* json_bytes =
        g_bytes_new_take(contents, length);

    auto* callback_data = new CompileData{
        manager
    };

    // Compilación asíncrona
    webkit_user_content_filter_store_save(
        store,
        FILTER_ID,
        json_bytes,
        nullptr,
        on_filter_compiled,
        callback_data
    );

    g_bytes_unref(json_bytes);
    g_object_unref(store);

    return true;
}

} // namespace BacusAdBlock

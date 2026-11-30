#include "bacus_location.hpp"

#include <json-glib/json-glib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace bacus::app {

struct BacusLocation::CallbackData {
    BacusLocation* self = nullptr;
    std::weak_ptr<int> lifetime;
    SoupMessage* message = nullptr;
};

namespace {

constexpr const char* BEACONDB_URL =
    "https://api.beacondb.net/v1/geolocate";

struct AccessPoint {
    std::string mac;
};

std::vector<std::string> split_nmcli_fields(
    const std::string& line
) {
    std::vector<std::string> fields;
    std::string field;
    bool escaped = false;

    for (char c : line) {
        if (escaped) {
            field += c;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == ':') {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }

    if (escaped) {
        field += '\\';
    }

    fields.push_back(field);
    return fields;
}

bool valid_public_bssid(
    const std::string& mac
) {
    unsigned int octets[6] = {};

    if (std::sscanf(
            mac.c_str(),
            "%2x:%2x:%2x:%2x:%2x:%2x",
            &octets[0], &octets[1], &octets[2],
            &octets[3], &octets[4], &octets[5]
        ) != 6) {
        return false;
    }

    for (unsigned int value : octets) {
        if (value > 255) {
            return false;
        }
    }

    // No usar MAC multicast ni administradas localmente.
    if ((octets[0] & 0x03u) != 0) {
        return false;
    }

    bool all_zero = true;
    bool all_ff = true;

    for (unsigned int value : octets) {
        all_zero = all_zero && value == 0;
        all_ff = all_ff && value == 255;
    }

    if (all_zero || all_ff) {
        return false;
    }

    // Rango reservado por IANA: 00:00:5E.
    if (octets[0] == 0 &&
        octets[1] == 0 &&
        octets[2] == 0x5e) {
        return false;
    }

    return true;
}

std::vector<AccessPoint> parse_access_points(
    const std::string& output
) {
    std::vector<AccessPoint> result;
    std::istringstream stream(output);
    std::string line;

    while (std::getline(stream, line)) {
        const auto fields = split_nmcli_fields(line);

        if (fields.size() < 2) {
            continue;
        }

        const std::string& mac = fields[0];
        const std::string& ssid = fields[1];

        // Respetar la exclusión voluntaria de BeaconDB.
        constexpr const char* opt_out = "_nomap";

        if (ssid.size() >= 6 &&
            ssid.compare(
                ssid.size() - 6, 6, opt_out
            ) == 0) {
            continue;
        }

        if (!valid_public_bssid(mac)) {
            continue;
        }

        const bool duplicate = std::any_of(
            result.begin(),
            result.end(),
            [&mac](const AccessPoint& item) {
                return item.mac == mac;
            }
        );

        if (!duplicate) {
            result.push_back({mac});
        }
    }

    return result;
}

} // namespace

BacusLocation::BacusLocation(
    WebKitWebContext* context
) : lifetime_(std::make_shared<int>(0)) {

    if (!WEBKIT_IS_WEB_CONTEXT(context)) {
        throw std::invalid_argument(
            "Bacus Location necesita un contexto WebKit válido."
        );
    }

    manager_ = webkit_web_context_get_geolocation_manager(context);

    if (!manager_) {
        throw std::runtime_error(
            "No se pudo obtener WebKitGeolocationManager."
        );
    }

    g_object_ref(manager_);

    session_ = soup_session_new();

    soup_session_set_user_agent(
        session_,
        "BacusExplorer/0.1.0 (Bacus Location)"
    );

    start_handler_ = g_signal_connect(
        manager_,
        "start",
        G_CALLBACK(BacusLocation::on_start),
        this
    );

    stop_handler_ = g_signal_connect(
        manager_,
        "stop",
        G_CALLBACK(BacusLocation::on_stop),
        this
    );
}

BacusLocation::~BacusLocation() {
    lifetime_.reset();
    active_ = false;

    if (manager_) {
        if (start_handler_ &&
            g_signal_handler_is_connected(
                manager_, start_handler_)) {
            g_signal_handler_disconnect(
                manager_, start_handler_);
        }

        if (stop_handler_ &&
            g_signal_handler_is_connected(
                manager_, stop_handler_)) {
            g_signal_handler_disconnect(
                manager_, stop_handler_);
        }
    }

    if (cancellable_) {
        g_cancellable_cancel(cancellable_);
        g_clear_object(&cancellable_);
    }

    g_clear_object(&session_);
    g_clear_object(&manager_);
}

bool BacusLocation::is_active() const noexcept {
    return active_;
}

gboolean BacusLocation::on_start(
    WebKitGeolocationManager*,
    gpointer data
) {
    auto* self = static_cast<BacusLocation*>(data);

    if (!self->active_) {
        self->active_ = true;
        self->start_lookup();
    }

    // Bacus Location se hace cargo; no usar GeoClue.
    return TRUE;
}

void BacusLocation::on_stop(
    WebKitGeolocationManager*,
    gpointer data
) {
    auto* self = static_cast<BacusLocation*>(data);

    self->active_ = false;

    if (self->cancellable_) {
        g_cancellable_cancel(self->cancellable_);
        g_clear_object(&self->cancellable_);
    }
}

void BacusLocation::fail(const char* message) {
    if (active_ && manager_) {
        webkit_geolocation_manager_failed(
            manager_,
            message
        );
    }
}

void BacusLocation::start_lookup() {
    if (!active_) {
        return;
    }

    if (cancellable_) {
        g_cancellable_cancel(cancellable_);
        g_clear_object(&cancellable_);
    }

    cancellable_ = g_cancellable_new();

    GError* error = nullptr;

    GSubprocess* process = g_subprocess_new(
        static_cast<GSubprocessFlags>(
            G_SUBPROCESS_FLAGS_STDOUT_PIPE |
            G_SUBPROCESS_FLAGS_STDERR_SILENCE
        ),
        &error,
        "nmcli",
        "--terse",
        "--escape",
        "yes",
        "--fields",
        "BSSID,SSID",
        "device",
        "wifi",
        "list",
        "--rescan",
        "yes",
        nullptr
    );

    if (!process) {
        if (error) {
            g_error_free(error);
        }

        fail("No se pudo iniciar el escaneo Wi-Fi de Bacus Location.");
        return;
    }

    auto* callback = new CallbackData{
        this,
        lifetime_,
        nullptr
    };

    g_subprocess_communicate_utf8_async(
        process,
        nullptr,
        cancellable_,
        BacusLocation::on_scan_finished,
        callback
    );

    g_object_unref(process);
}

void BacusLocation::on_scan_finished(
    GObject* source,
    GAsyncResult* result,
    gpointer data
) {
    std::unique_ptr<CallbackData> callback(
        static_cast<CallbackData*>(data)
    );

    auto* process = G_SUBPROCESS(source);

    gchar* output = nullptr;
    gchar* errors = nullptr;
    GError* error = nullptr;

    const gboolean success =
        g_subprocess_communicate_utf8_finish(
            process,
            result,
            &output,
            &errors,
            &error
        );

    auto lifetime = callback->lifetime.lock();

    if (!lifetime || !callback->self) {
        g_free(output);
        g_free(errors);
        g_clear_error(&error);
        return;
    }

    BacusLocation* self = callback->self;

    if (!self->active_) {
        g_free(output);
        g_free(errors);
        g_clear_error(&error);
        return;
    }

    const bool process_ok =
        success && g_subprocess_get_successful(process);

    g_free(errors);

    if (!process_ok) {
        g_free(output);
        g_clear_error(&error);

        self->fail(
            "NetworkManager no pudo completar el escaneo Wi-Fi."
        );
        return;
    }

    const std::string scan = output ? output : "";
    g_free(output);
    g_clear_error(&error);

    self->send_lookup(scan);
}

void BacusLocation::send_lookup(
    const std::string& nmcli_output
) {
    const auto access_points =
        parse_access_points(nmcli_output);

    if (access_points.size() < 2) {
        fail(
            "Bacus Location necesita al menos dos puntos Wi-Fi válidos."
        );
        return;
    }

    JsonBuilder* builder = json_builder_new();

    json_builder_begin_object(builder);

    json_builder_set_member_name(builder, "considerIp");
    json_builder_add_boolean_value(builder, FALSE);

    json_builder_set_member_name(builder, "wifiAccessPoints");
    json_builder_begin_array(builder);

    for (const auto& point : access_points) {
        json_builder_begin_object(builder);

        json_builder_set_member_name(builder, "macAddress");
        json_builder_add_string_value(
            builder,
            point.mac.c_str()
        );

        json_builder_end_object(builder);
    }

    json_builder_end_array(builder);
    json_builder_end_object(builder);

    JsonNode* root = json_builder_get_root(builder);

    JsonGenerator* generator = json_generator_new();
    json_generator_set_root(generator, root);

    gsize body_size = 0;
    gchar* body = json_generator_to_data(
        generator,
        &body_size
    );

    GBytes* bytes = g_bytes_new_take(
        body,
        body_size
    );

    SoupMessage* message = soup_message_new(
        "POST",
        BEACONDB_URL
    );

    if (!message) {
        g_bytes_unref(bytes);
        g_object_unref(generator);
        json_node_free(root);
        g_object_unref(builder);

        fail("No se pudo preparar la consulta a BeaconDB.");
        return;
    }

    soup_message_set_request_body_from_bytes(
        message,
        "application/json",
        bytes
    );

    soup_message_headers_append(
        soup_message_get_request_headers(message),
        "Accept",
        "application/json"
    );

    g_bytes_unref(bytes);
    g_object_unref(generator);
    json_node_free(root);
    g_object_unref(builder);

    auto* callback = new CallbackData{
        this,
        lifetime_,
        SOUP_MESSAGE(g_object_ref(message))
    };

    soup_session_send_and_read_async(
        session_,
        message,
        G_PRIORITY_DEFAULT,
        cancellable_,
        BacusLocation::on_lookup_finished,
        callback
    );

    g_object_unref(message);
}

void BacusLocation::on_lookup_finished(
    GObject* source,
    GAsyncResult* result,
    gpointer data
) {
    std::unique_ptr<CallbackData> callback(
        static_cast<CallbackData*>(data)
    );

    auto* session = SOUP_SESSION(source);
    SoupMessage* message = callback->message;

    GError* error = nullptr;

    GBytes* response = soup_session_send_and_read_finish(
        session,
        result,
        &error
    );

    auto lifetime = callback->lifetime.lock();

    if (!lifetime || !callback->self) {
        if (response) {
            g_bytes_unref(response);
        }

        g_clear_error(&error);
        g_clear_object(&message);
        return;
    }

    BacusLocation* self = callback->self;

    if (!self->active_) {
        if (response) {
            g_bytes_unref(response);
        }

        g_clear_error(&error);
        g_clear_object(&message);
        return;
    }

    if (!response ||
        soup_message_get_status(message) != SOUP_STATUS_OK) {
        if (response) {
            g_bytes_unref(response);
        }

        g_clear_error(&error);
        g_clear_object(&message);

        self->fail(
            "BeaconDB no pudo localizar los puntos Wi-Fi."
        );
        return;
    }

    gsize response_size = 0;
    const gchar* response_data =
        static_cast<const gchar*>(
            g_bytes_get_data(response, &response_size)
        );

    JsonParser* parser = json_parser_new();

    const gboolean parsed = json_parser_load_from_data(
        parser,
        response_data,
        static_cast<gssize>(response_size),
        &error
    );

    bool valid = false;
    double latitude = 0.0;
    double longitude = 0.0;
    double accuracy = 0.0;

    if (parsed) {
        JsonNode* root = json_parser_get_root(parser);

        if (root && JSON_NODE_HOLDS_OBJECT(root)) {
            JsonObject* object = json_node_get_object(root);

            if (json_object_has_member(object, "location") &&
                json_object_has_member(object, "accuracy")) {

                JsonObject* location =
                    json_object_get_object_member(
                        object,
                        "location"
                    );

                if (location &&
                    json_object_has_member(location, "lat") &&
                    json_object_has_member(location, "lng")) {

                    latitude =
                        json_object_get_double_member(location, "lat");

                    longitude =
                        json_object_get_double_member(location, "lng");

                    accuracy =
                        json_object_get_double_member(object, "accuracy");

                    valid =
                        std::isfinite(latitude) &&
                        std::isfinite(longitude) &&
                        std::isfinite(accuracy) &&
                        latitude >= -90.0 &&
                        latitude <= 90.0 &&
                        longitude >= -180.0 &&
                        longitude <= 180.0 &&
                        accuracy > 0.0;
                }
            }
        }
    }

    g_object_unref(parser);
    g_bytes_unref(response);
    g_clear_error(&error);
    g_clear_object(&message);

    if (!valid) {
        self->fail(
            "BeaconDB devolvió una respuesta de ubicación inválida."
        );
        return;
    }

    WebKitGeolocationPosition* position =
        webkit_geolocation_position_new(
            latitude,
            longitude,
            accuracy
        );

    if (!position) {
        self->fail(
            "No se pudo crear la posición geográfica."
        );
        return;
    }

    webkit_geolocation_manager_update_position(
        self->manager_,
        position
    );

    webkit_geolocation_position_free(position);
}

} // namespace bacus::app

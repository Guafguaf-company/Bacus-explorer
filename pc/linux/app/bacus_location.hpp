#pragma once

#include <webkit2/webkit2.h>
#include <libsoup/soup.h>

#include <memory>
#include <string>

namespace bacus::app {

class BacusLocation {
public:
    explicit BacusLocation(WebKitWebContext* context);
    ~BacusLocation();

    BacusLocation(const BacusLocation&) = delete;
    BacusLocation& operator=(const BacusLocation&) = delete;

    bool is_active() const noexcept;

private:
    struct CallbackData;

    static gboolean on_start(
        WebKitGeolocationManager* manager,
        gpointer data
    );

    static void on_stop(
        WebKitGeolocationManager* manager,
        gpointer data
    );

    static void on_scan_finished(
        GObject* source,
        GAsyncResult* result,
        gpointer data
    );

    static void on_lookup_finished(
        GObject* source,
        GAsyncResult* result,
        gpointer data
    );

    void start_lookup();
    void send_lookup(const std::string& nmcli_output);
    void fail(const char* message);

    WebKitGeolocationManager* manager_ = nullptr;
    SoupSession* session_ = nullptr;
    GCancellable* cancellable_ = nullptr;

    gulong start_handler_ = 0;
    gulong stop_handler_ = 0;

    std::shared_ptr<int> lifetime_;
    bool active_ = false;
};

} // namespace bacus::app

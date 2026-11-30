
#pragma once

#include <gtk/gtk.h>

#include <string>
#include <vector>

namespace bacus::app {

enum class DownloadVisualStatus {
    Active,
    Completed,
    Failed
};

struct DownloadViewItem {
    std::string filename;
    double progress = 0.0;
    double speed_bytes_per_second = 0.0;
    DownloadVisualStatus status = DownloadVisualStatus::Active;
};

class DownloadsWindow {
public:
    explicit DownloadsWindow(GtkApplication* application);
    ~DownloadsWindow();

    DownloadsWindow(const DownloadsWindow&) = delete;
    DownloadsWindow& operator=(const DownloadsWindow&) = delete;

    void show();
    void update(const std::vector<DownloadViewItem>& items);

private:
    enum class TurtleState {
        Waiting,
        PickingUp,
        GoingToFolder,
        Delivering,
        ReturningToInternet
    };

    GtkWidget* window_ = nullptr;
    GtkWidget* drawing_area_ = nullptr;

    GdkPixbuf* turtle_ = nullptr;
    GdkPixbuf* internet_ = nullptr;
    GdkPixbuf* folder_ = nullptr;

    std::vector<DownloadViewItem> items_;
    std::vector<std::string> carried_files_;

    guint animation_timer_id_ = 0;

    double turtle_position_ = 0.0;
    double movement_direction_ = 1.0;
    TurtleState turtle_state_ = TurtleState::Waiting;

    int phase_ticks_ = 0;

    static gboolean on_draw(
        GtkWidget*, cairo_t*, gpointer);

    static gboolean on_animation_tick(gpointer);

    static gboolean on_close(
        GtkWidget*, GdkEvent*, gpointer);

    void draw(cairo_t* cr, int width, int height);
    void load_images();
    void redraw();
};

} // namespace bacus::app


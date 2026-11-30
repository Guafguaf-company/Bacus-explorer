
#include "downloads_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace bacus::app {

namespace {

constexpr int WINDOW_WIDTH = 680;
constexpr int WINDOW_HEIGHT = 460;

void rounded_rectangle(
    cairo_t* cr,
    double x,
    double y,
    double width,
    double height,
    double radius)
{
    const double r = std::min(
        radius, std::min(width, height) / 2.0);

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - r, y + r, r,
              -G_PI / 2.0, 0.0);
    cairo_arc(cr, x + width - r, y + height - r, r,
              0.0, G_PI / 2.0);
    cairo_arc(cr, x + r, y + height - r, r,
              G_PI / 2.0, G_PI);
    cairo_arc(cr, x + r, y + r, r,
              G_PI, 3.0 * G_PI / 2.0);
    cairo_close_path(cr);
}

void draw_text(
    cairo_t* cr,
    const std::string& text,
    double x,
    double y,
    double size,
    double red = 0.15,
    double green = 0.17,
    double blue = 0.21)
{
    cairo_select_font_face(
        cr, "Sans",
        CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_NORMAL);

    cairo_set_font_size(cr, size);
    cairo_set_source_rgb(cr, red, green, blue);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, text.c_str());
}

void draw_image(
    cairo_t* cr,
    GdkPixbuf* image,
    double x,
    double y,
    int width,
    int height)
{
    if (!image) {
        return;
    }

    const int original_width =
        gdk_pixbuf_get_width(image);

    const int original_height =
        gdk_pixbuf_get_height(image);

    if (original_width <= 0 || original_height <= 0) {
        return;
    }

    const double scale = std::min(
        static_cast<double>(width) / original_width,
        static_cast<double>(height) / original_height);

    const int scaled_width =
        std::max(1, static_cast<int>(original_width * scale));

    const int scaled_height =
        std::max(1, static_cast<int>(original_height * scale));

    GdkPixbuf* scaled = gdk_pixbuf_scale_simple(
        image,
        scaled_width,
        scaled_height,
        GDK_INTERP_BILINEAR);

    if (!scaled) {
        return;
    }

    const double offset_x = (width - scaled_width) / 2.0;
    const double offset_y = (height - scaled_height) / 2.0;

    gdk_cairo_set_source_pixbuf(
        cr, scaled, x + offset_x, y + offset_y);

    cairo_paint(cr);
    g_object_unref(scaled);
}

std::string extension_of(const std::string& filename)
{
    const std::size_t dot = filename.find_last_of('.');

    if (dot == std::string::npos) {
        return "FILE";
    }

    std::string extension = filename.substr(dot + 1);

    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char c) {
            return static_cast<char>(g_ascii_toupper(c));
        });

    if (extension.size() > 5) {
        extension.resize(5);
    }

    return extension;
}

void draw_file_icon(
    cairo_t* cr,
    const std::string& filename,
    double x,
    double y)
{
    const std::string extension = extension_of(filename);

    cairo_save(cr);

    rounded_rectangle(cr, x + 2, y + 3, 43, 51, 4);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.18);
    cairo_fill(cr);

    rounded_rectangle(cr, x, y, 43, 51, 4);
    cairo_set_source_rgb(cr, 0.98, 0.98, 0.96);
    cairo_fill_preserve(cr);

    cairo_set_source_rgb(cr, 0.72, 0.74, 0.76);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_move_to(cr, x + 30, y);
    cairo_line_to(cr, x + 43, y + 13);
    cairo_line_to(cr, x + 30, y + 13);
    cairo_close_path(cr);

    cairo_set_source_rgb(cr, 0.84, 0.86, 0.88);
    cairo_fill(cr);

    if (extension == "MP3" || extension == "WAV" ||
        extension == "OGG" || extension == "FLAC") {

        draw_text(cr, "♪", x + 11, y + 34, 25,
                  0.15, 0.39, 0.78);

    } else if (extension == "ISO") {

        cairo_arc(cr, x + 21, y + 29, 12, 0, 2 * G_PI);
        cairo_set_source_rgb(cr, 0.34, 0.57, 0.78);
        cairo_fill_preserve(cr);

        cairo_set_source_rgb(cr, 0.16, 0.31, 0.47);
        cairo_set_line_width(cr, 1.3);
        cairo_stroke(cr);

        cairo_arc(cr, x + 21, y + 29, 4, 0, 2 * G_PI);
        cairo_set_source_rgb(cr, 0.94, 0.95, 0.97);
        cairo_fill(cr);

    } else if (extension == "PDF") {

        draw_text(cr, "PDF", x + 5, y + 34, 12,
                  0.78, 0.16, 0.15);

    } else if (extension == "ZIP" || extension == "7Z" ||
               extension == "RAR" || extension == "TAR") {

        draw_text(cr, "ZIP", x + 5, y + 34, 12,
                  0.67, 0.42, 0.12);

    } else if (extension == "JPG" || extension == "PNG" ||
               extension == "WEBP" || extension == "GIF") {

        draw_text(cr, "IMG", x + 5, y + 34, 12,
                  0.18, 0.55, 0.35);

    } else {

        draw_text(cr, extension, x + 4, y + 34, 10,
                  0.28, 0.35, 0.46);
    }

    cairo_restore(cr);
}

} // namespace

DownloadsWindow::DownloadsWindow(GtkApplication* application)
{
    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);

    gtk_window_set_application(
        GTK_WINDOW(window_), application);

    gtk_window_set_title(
        GTK_WINDOW(window_), "Bacus Explorer — Descargas");

    gtk_window_set_default_size(
        GTK_WINDOW(window_), WINDOW_WIDTH, WINDOW_HEIGHT);

    gtk_window_set_resizable(
        GTK_WINDOW(window_), FALSE);

    drawing_area_ = gtk_drawing_area_new();

    gtk_widget_set_size_request(
        drawing_area_, WINDOW_WIDTH, WINDOW_HEIGHT);

    gtk_container_add(
        GTK_CONTAINER(window_), drawing_area_);

    g_signal_connect(
        drawing_area_, "draw",
        G_CALLBACK(on_draw), this);

    g_signal_connect(
        window_, "delete-event",
        G_CALLBACK(on_close), this);

    load_images();

    animation_timer_id_ = g_timeout_add(
        100, on_animation_tick, this);
}

DownloadsWindow::~DownloadsWindow()
{
    if (animation_timer_id_ != 0) {
        g_source_remove(animation_timer_id_);
        animation_timer_id_ = 0;
    }

    if (turtle_) {
        g_object_unref(turtle_);
    }

    if (internet_) {
        g_object_unref(internet_);
    }

    if (folder_) {
        g_object_unref(folder_);
    }

    if (window_) {
        gtk_widget_destroy(window_);
        window_ = nullptr;
    }
}

void DownloadsWindow::load_images()
{
    const gchar* pictures =
        g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);

    gchar* fallback = nullptr;

    if (!pictures || !*pictures) {
        fallback = g_build_filename(
            g_get_home_dir(), "Imágenes", nullptr);
        pictures = fallback;
    }

    auto load = [pictures](const char* filename) -> GdkPixbuf* {
        gchar* path = g_build_filename(
            pictures, filename, nullptr);

        GError* error = nullptr;

        GdkPixbuf* image = gdk_pixbuf_new_from_file(
            path, &error);

        if (error) {
            g_warning(
                "No se pudo cargar %s: %s",
                path, error->message);
            g_error_free(error);
        }

        g_free(path);
        return image;
    };

    turtle_ = load("tortuga.jpg");
    internet_ = load("logo-de-internet.webp");
    folder_ = load("carpeta-buena.png");

    g_free(fallback);
}

void DownloadsWindow::show()
{
    gtk_widget_show_all(window_);
    redraw();
}

void DownloadsWindow::update(
    const std::vector<DownloadViewItem>& items)
{
    items_ = items;
    redraw();
}

void DownloadsWindow::redraw()
{
    if (drawing_area_) {
        gtk_widget_queue_draw(drawing_area_);
    }
}

gboolean DownloadsWindow::on_draw(
    GtkWidget*, cairo_t* cr, gpointer data)
{
    auto* self = static_cast<DownloadsWindow*>(data);

    GtkAllocation allocation;
    gtk_widget_get_allocation(
        self->drawing_area_, &allocation);

    self->draw(
        cr, allocation.width, allocation.height);

    return FALSE;
}

gboolean DownloadsWindow::on_animation_tick(gpointer data)
{
    auto* self = static_cast<DownloadsWindow*>(data);

    double speed = 0.0;

    for (const auto& item : self->items_) {
        if (item.status == DownloadVisualStatus::Active) {
            speed += std::max(0.0, item.speed_bytes_per_second);
        }
    }

    if (speed > 0.0) {
        // Más velocidad real significa más movimiento.
        const double megabytes_per_second =
            speed / (1024.0 * 1024.0);

        const double movement = std::clamp(
            0.4 + megabytes_per_second * 4.0,
            0.4,
            5.0
        );

        self->turtle_position_ +=
            self->movement_direction_ * movement;

        if (self->turtle_position_ >= 75.0) {
            self->turtle_position_ = 75.0;
            self->movement_direction_ = -1.0;
        } else if (self->turtle_position_ <= 0.0) {
            self->turtle_position_ = 0.0;
            self->movement_direction_ = 1.0;
        }
    }

    self->redraw();
    return G_SOURCE_CONTINUE;
}

gboolean DownloadsWindow::on_close(
    GtkWidget* widget, GdkEvent*, gpointer)
{
    gtk_widget_hide(widget);
    return TRUE;
}

void DownloadsWindow::draw(
    cairo_t* cr, int width, int height)
{
    cairo_set_source_rgb(cr, 0.95, 0.96, 0.98);
    cairo_paint(cr);

    draw_text(
        cr, "Descargas", 22, 30, 19,
        0.12, 0.15, 0.20);

    draw_text(
        cr, "Baco está llevando tus archivos",
        22, 52, 11, 0.40, 0.43, 0.48);

    rounded_rectangle(cr, 14, 67, width - 28, 190, 14);
    cairo_set_source_rgb(cr, 0.89, 0.92, 0.96);
    cairo_fill(cr);

    draw_image(cr, internet_, 32, 112, 80, 80);
    draw_text(cr, "Internet", 40, 207, 11);

    draw_image(cr, folder_, width - 115, 112, 80, 80);
    draw_text(cr, "Descargas", width - 115, 207, 11);

    const double turtle_x =
        145.0 + turtle_position_ * 2.0;

    const double turtle_y = 115.0;

    draw_image(
        cr, turtle_,
        turtle_x, turtle_y,
        190, 108);

    std::vector<const DownloadViewItem*> active_items;

    for (const auto& item : items_) {
        if (item.status == DownloadVisualStatus::Active) {
            active_items.push_back(&item);
        }
    }

    const std::size_t visible =
        std::min<std::size_t>(active_items.size(), 4);

    const double total_width =
        static_cast<double>(visible) * 48.0;

    const double start_x =
        turtle_x + 95.0 - total_width / 2.0;

    for (std::size_t i = 0; i < visible; ++i) {
        draw_file_icon(
            cr,
            active_items[i]->filename,
            start_x + i * 48.0,
            turtle_y + 14.0);
    }

    draw_text(cr, "Archivos", 22, 282, 14);

    if (items_.empty()) {
        draw_text(
            cr, "Todavía no hay descargas.",
            25, 315, 12, 0.48, 0.50, 0.54);
        return;
    }

    const std::size_t max_rows =
        std::min<std::size_t>(items_.size(), 4);

    for (std::size_t i = 0; i < max_rows; ++i) {
        const auto& item = items_[i];
        const double y = 310.0 + i * 34.0;

        std::string name = item.filename;

        if (name.size() > 34) {
            name = name.substr(0, 31) + "...";
        }

        draw_text(cr, name, 25, y, 11);

        const char* status = "Descargando";

        if (item.status == DownloadVisualStatus::Completed) {
            status = "Completado";
        } else if (item.status == DownloadVisualStatus::Failed) {
            status = "Error";
        }

        draw_text(
            cr, status,
            width - 115, y, 10,
            0.35, 0.38, 0.43);

        const double bar_x = 25.0;
        const double bar_y = y + 7.0;
        const double bar_width = width - 155.0;

        rounded_rectangle(
            cr, bar_x, bar_y, bar_width, 5.0, 2.5);

        cairo_set_source_rgb(cr, 0.82, 0.85, 0.89);
        cairo_fill(cr);

        if (item.status != DownloadVisualStatus::Failed) {
            const double progress =
                item.status == DownloadVisualStatus::Completed
                    ? 1.0
                    : std::clamp(item.progress, 0.0, 1.0);

            if (progress > 0.0) {
                rounded_rectangle(
                    cr, bar_x, bar_y,
                    bar_width * progress, 5.0, 2.5);

                cairo_set_source_rgb(cr, 0.20, 0.52, 0.88);
                cairo_fill(cr);
            }
        }
    }
}

} // namespace bacus::app


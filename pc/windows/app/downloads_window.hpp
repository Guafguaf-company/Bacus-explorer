#pragma once

#include <windows.h>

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
    explicit DownloadsWindow(HWND owner);
    ~DownloadsWindow();

    DownloadsWindow(const DownloadsWindow&) = delete;
    DownloadsWindow& operator=(const DownloadsWindow&) = delete;

    void show();
    void update(const std::vector<DownloadViewItem>& items);

private:
    static constexpr UINT_PTR ANIMATION_TIMER_ID = 1;

    HWND window_ = nullptr;
    HWND owner_ = nullptr;

    std::vector<DownloadViewItem> items_;

    unsigned int animation_frame_ = 0;

    static LRESULT CALLBACK window_proc(
        HWND window,
        UINT message,
        WPARAM wparam,
        LPARAM lparam
    );

    LRESULT handle_message(
        UINT message,
        WPARAM wparam,
        LPARAM lparam
    );

    void create_controls();
    void paint();
    void open_downloads_folder() const;
};

} // namespace bacus::app

#define UNICODE
#define _UNICODE

#include "downloads_window.hpp"

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace bacus::app {

namespace {

constexpr wchar_t WINDOW_CLASS[] =
    L"BacusExplorerDownloadsWindow";

constexpr int WINDOW_WIDTH = 720;
constexpr int WINDOW_HEIGHT = 520;

constexpr int OPEN_FOLDER_BUTTON_ID = 2001;

constexpr int HEADER_HEIGHT = 105;
constexpr int ROW_HEIGHT = 76;
constexpr int LEFT_MARGIN = 24;

std::wstring to_wide(const std::string& value)
{
    if (value.empty()) {
        return {};
    }

    const int size = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        nullptr,
        0
    );

    if (size <= 0) {
        return L"";
    }

    std::wstring result(
        static_cast<std::size_t>(size),
        L'\0'
    );

    const int converted = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        result.data(),
        size
    );

    if (converted <= 0) {
        return L"";
    }

    result.resize(static_cast<std::size_t>(converted - 1));
    return result;
}

std::wstring format_speed(double bytes_per_second)
{
    if (!std::isfinite(bytes_per_second) ||
        bytes_per_second < 0.0) {
        bytes_per_second = 0.0;
    }

    wchar_t buffer[96] = {};

    if (bytes_per_second >= 1024.0 * 1024.0) {
        swprintf_s(
            buffer,
            L"%.2f MB/s",
            bytes_per_second / (1024.0 * 1024.0)
        );
    } else if (bytes_per_second >= 1024.0) {
        swprintf_s(
            buffer,
            L"%.1f KB/s",
            bytes_per_second / 1024.0
        );
    } else {
        swprintf_s(
            buffer,
            L"%.0f B/s",
            bytes_per_second
        );
    }

    return buffer;
}

std::wstring status_text(DownloadVisualStatus status)
{
    switch (status) {
    case DownloadVisualStatus::Active:
        return L"Descargando";

    case DownloadVisualStatus::Completed:
        return L"Completada";

    case DownloadVisualStatus::Failed:
        return L"Error";
    }

    return L"Desconocido";
}

COLORREF status_color(DownloadVisualStatus status)
{
    switch (status) {
    case DownloadVisualStatus::Active:
        return RGB(45, 112, 190);

    case DownloadVisualStatus::Completed:
        return RGB(38, 142, 92);

    case DownloadVisualStatus::Failed:
        return RGB(190, 65, 65);
    }

    return RGB(100, 100, 100);
}

void draw_text(
    HDC dc,
    const std::wstring& text,
    int x,
    int y,
    COLORREF color,
    int font_size,
    bool bold = false
)
{
    HFONT font = CreateFontW(
        -font_size,
        0,
        0,
        0,
        bold ? FW_SEMIBOLD : FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Segoe UI"
    );

    HGDIOBJ old_font = SelectObject(dc, font);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);

    TextOutW(
        dc,
        x,
        y,
        text.c_str(),
        static_cast<int>(text.size())
    );

    SelectObject(dc, old_font);
    DeleteObject(font);
}

void fill_rectangle(
    HDC dc,
    int left,
    int top,
    int right,
    int bottom,
    COLORREF color
)
{
    RECT rectangle {
        left,
        top,
        right,
        bottom
    };

    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rectangle, brush);
    DeleteObject(brush);
}

void draw_rounded_bar(
    HDC dc,
    int left,
    int top,
    int right,
    int bottom,
    COLORREF color
)
{
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_NULL, 0, color);

    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);

    RoundRect(
        dc,
        left,
        top,
        right,
        bottom,
        7,
        7
    );

    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);

    DeleteObject(brush);
    DeleteObject(pen);
}

} // namespace

DownloadsWindow::DownloadsWindow(HWND owner)
    : owner_(owner)
{
    WNDCLASSEXW window_class {};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = DownloadsWindow::window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground =
        CreateSolidBrush(RGB(246, 247, 249));
    window_class.lpszClassName = WINDOW_CLASS;

    if (!RegisterClassExW(&window_class)) {
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return;
        }
    }

    window_ = CreateWindowExW(
        WS_EX_APPWINDOW,
        WINDOW_CLASS,
        L"Bacus Explorer — Descargas",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        owner_,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (window_) {
        create_controls();
    }
}

DownloadsWindow::~DownloadsWindow()
{
    if (window_ && IsWindow(window_)) {
        KillTimer(window_, ANIMATION_TIMER_ID);
        DestroyWindow(window_);
    }
}

void DownloadsWindow::create_controls()
{
    if (!window_) {
        return;
    }

    CreateWindowExW(
        0,
        L"BUTTON",
        L"Abrir carpeta de descargas",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        470,
        24,
        210,
        34,
        window_,
        reinterpret_cast<HMENU>(
            static_cast<INT_PTR>(OPEN_FOLDER_BUTTON_ID)
        ),
        GetModuleHandleW(nullptr),
        nullptr
    );

    SetTimer(
        window_,
        ANIMATION_TIMER_ID,
        120,
        nullptr
    );
}

void DownloadsWindow::show()
{
    if (!window_) {
        return;
    }

    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
    UpdateWindow(window_);
}

void DownloadsWindow::update(
    const std::vector<DownloadViewItem>& items
)
{
    items_ = items;

    if (window_) {
        InvalidateRect(window_, nullptr, FALSE);
    }
}

LRESULT CALLBACK DownloadsWindow::window_proc(
    HWND window,
    UINT message,
    WPARAM wparam,
    LPARAM lparam
)
{
    DownloadsWindow* self =
        reinterpret_cast<DownloadsWindow*>(
            GetWindowLongPtrW(window, GWLP_USERDATA)
        );

    if (message == WM_NCCREATE) {
        const auto* create =
            reinterpret_cast<CREATESTRUCTW*>(lparam);

        self = static_cast<DownloadsWindow*>(
            create->lpCreateParams
        );

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(self)
        );
    }

    if (self) {
        return self->handle_message(
            message,
            wparam,
            lparam
        );
    }

    return DefWindowProcW(
        window,
        message,
        wparam,
        lparam
    );
}

LRESULT DownloadsWindow::handle_message(
    UINT message,
    WPARAM wparam,
    LPARAM lparam
)
{
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wparam) == OPEN_FOLDER_BUTTON_ID) {
            open_downloads_folder();
            return 0;
        }
        break;

    case WM_TIMER:
        if (wparam == ANIMATION_TIMER_ID) {
            ++animation_frame_;
            InvalidateRect(window_, nullptr, FALSE);
            return 0;
        }
        break;

    case WM_MOUSEWHEEL:
        if (GET_WHEEL_DELTA_WPARAM(wparam) < 0) {
            SendMessageW(window_, WM_VSCROLL, SB_LINEDOWN, 0);
        } else {
            SendMessageW(window_, WM_VSCROLL, SB_LINEUP, 0);
        }
        return 0;

    case WM_VSCROLL:
        if (LOWORD(wparam) == SB_LINEUP ||
            LOWORD(wparam) == SB_PAGEUP) {
            scroll_offset_ = std::max(0, scroll_offset_ - 1);
        } else if (
            LOWORD(wparam) == SB_LINEDOWN ||
            LOWORD(wparam) == SB_PAGEDOWN
        ) {
            const int maximum =
                std::max(0, static_cast<int>(items_.size()) - 1);

            scroll_offset_ = std::min(
                maximum,
                scroll_offset_ + 1
            );
        }

        InvalidateRect(window_, nullptr, FALSE);
        return 0;

    case WM_PAINT:
        paint();
        return 0;

    case WM_CLOSE:
        ShowWindow(window_, SW_HIDE);
        return 0;

    case WM_DESTROY:
        KillTimer(window_, ANIMATION_TIMER_ID);
        return 0;
    }

    return DefWindowProcW(
        window_,
        message,
        wparam,
        lparam
    );
}

void DownloadsWindow::paint()
{
    PAINTSTRUCT paint_state {};
    HDC target = BeginPaint(window_, &paint_state);

    RECT client {};
    GetClientRect(window_, &client);

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;

    HDC memory = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(
        target,
        width,
        height
    );

    HGDIOBJ old_bitmap = SelectObject(memory, bitmap);

    fill_rectangle(
        memory,
        0,
        0,
        width,
        height,
        RGB(246, 247, 249)
    );

    draw_text(
        memory,
        L"Descargas",
        LEFT_MARGIN,
        22,
        RGB(35, 42, 52),
        25,
        true
    );

    draw_text(
        memory,
        L"Archivos descargados con Bacus Explorer",
        LEFT_MARGIN,
        60,
        RGB(105, 112, 122),
        13
    );

    // Baco: pequeño icono de tortuga dibujado con GDI.
    const int turtle_x = width - 55;
    const int turtle_y = 72 + static_cast<int>(
        std::sin(animation_frame_ * 0.12) * 2.0
    );

    HBRUSH shell = CreateSolidBrush(RGB(112, 83, 49));
    HBRUSH skin = CreateSolidBrush(RGB(133, 112, 75));

    HGDIOBJ old_brush = SelectObject(memory, skin);
    Ellipse(
        memory,
        turtle_x - 22,
        turtle_y - 7,
        turtle_x + 22,
        turtle_y + 14
    );

    SelectObject(memory, shell);
    Ellipse(
        memory,
        turtle_x - 17,
        turtle_y - 15,
        turtle_x + 15,
        turtle_y + 10
    );

    SelectObject(memory, old_brush);
    DeleteObject(shell);
    DeleteObject(skin);

    fill_rectangle(
        memory,
        0,
        HEADER_HEIGHT,
        width,
        HEADER_HEIGHT + 1,
        RGB(220, 223, 228)
    );

    if (items_.empty()) {
        draw_text(
            memory,
            L"No hay descargas todavía.",
            LEFT_MARGIN,
            HEADER_HEIGHT + 35,
            RGB(95, 103, 113),
            15
        );

        draw_text(
            memory,
            L"Cuando descargues un archivo, aparecerá aquí.",
            LEFT_MARGIN,
            HEADER_HEIGHT + 65,
            RGB(130, 136, 145),
            12
        );
    } else {
        const int available_height =
            height - HEADER_HEIGHT - 12;

        const int visible_rows =
            std::max(1, available_height / ROW_HEIGHT);

        const int start = std::min(
            scroll_offset_,
            std::max(
                0,
                static_cast<int>(items_.size()) - 1
            )
        );

        const int end = std::min(
            static_cast<int>(items_.size()),
            start + visible_rows
        );

        for (int index = start; index < end; ++index) {
            const DownloadViewItem& item =
                items_[static_cast<std::size_t>(index)];

            const int row_y =
                HEADER_HEIGHT + 10 +
                (index - start) * ROW_HEIGHT;

            fill_rectangle(
                memory,
                14,
                row_y,
                width - 14,
                row_y + ROW_HEIGHT - 7,
                RGB(255, 255, 255)
            );

            std::wstring filename = to_wide(item.filename);

            if (filename.empty()) {
                filename = L"Archivo sin nombre";
            }

            draw_text(
                memory,
                filename,
                LEFT_MARGIN,
                row_y + 9,
                RGB(42, 48, 58),
                14,
                true
            );

            draw_text(
                memory,
                status_text(item.status),
                LEFT_MARGIN,
                row_y + 34,
                status_color(item.status),
                11,
                true
            );

            const double progress = std::clamp(
                std::isfinite(item.progress)
                    ? item.progress
                    : 0.0,
                0.0,
                1.0
            );

            const int bar_left = 300;
            const int bar_right = width - 165;
            const int bar_top = row_y + 36;
            const int bar_bottom = row_y + 48;

            draw_rounded_bar(
                memory,
                bar_left,
                bar_top,
                bar_right,
                bar_bottom,
                RGB(230, 233, 237)
            );

            if (progress > 0.0) {
                const int fill_right = bar_left +
                    static_cast<int>(
                        (bar_right - bar_left) * progress
                    );

                draw_rounded_bar(
                    memory,
                    bar_left,
                    bar_top,
                    std::max(bar_left + 7, fill_right),
                    bar_bottom,
                    status_color(item.status)
                );
            }

            wchar_t percentage[32] = {};

            swprintf_s(
                percentage,
                L"%.0f%%",
                progress * 100.0
            );

            draw_text(
                memory,
                percentage,
                bar_right + 12,
                row_y + 33,
                RGB(65, 72, 82),
                11,
                true
            );

            if (item.status == DownloadVisualStatus::Active) {
                draw_text(
                    memory,
                    format_speed(item.speed_bytes_per_second),
                    bar_left,
                    row_y + 54,
                    RGB(120, 127, 137),
                    10
                );
            }
        }
    }

    BitBlt(
        target,
        0,
        0,
        width,
        height,
        memory,
        0,
        0,
        SRCCOPY
    );

    SelectObject(memory, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(memory);

    EndPaint(window_, &paint_state);
}

void DownloadsWindow::open_downloads_folder() const
{
    PWSTR downloads = nullptr;

    const HRESULT result = SHGetKnownFolderPath(
        FOLDERID_Downloads,
        KF_FLAG_DEFAULT,
        nullptr,
        &downloads
    );

    if (SUCCEEDED(result) && downloads) {
        ShellExecuteW(
            nullptr,
            L"open",
            downloads,
            nullptr,
            nullptr,
            SW_SHOWNORMAL
        );

        CoTaskMemFree(downloads);
        return;
    }

    wchar_t profile[MAX_PATH] = {};

    if (GetEnvironmentVariableW(
            L"USERPROFILE",
            profile,
            MAX_PATH
        ) > 0) {

        const std::wstring fallback =
            std::wstring(profile) + L"\\Downloads";

        ShellExecuteW(
            nullptr,
            L"open",
            fallback.c_str(),
            nullptr,
            nullptr,
            SW_SHOWNORMAL
        );
    }
}

} // namespace bacus::app

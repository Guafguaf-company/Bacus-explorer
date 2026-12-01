#define UNICODE
#define _UNICODE

#include <windows.h>

#include <WebKit/WKView.h>
#include <WebKit/WKPage.h>
#include <WebKit/WKPageConfigurationRef.h>
#include <WebKit/WKURL.h>
#include <WebKit/WKType.h>

#include <string>

namespace {

constexpr wchar_t WINDOW_CLASS[] = L"BacusExplorerWindows";
constexpr int ADDRESS_ID = 1001;
constexpr int NAVIGATE_ID = 1002;
constexpr int TOOLBAR_HEIGHT = 44;

struct BrowserState {
    HWND window = nullptr;
    HWND address = nullptr;
    HWND web_window = nullptr;
    WKViewRef web_view = nullptr;
};

std::string to_utf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8, 0,
        value.c_str(), -1,
        nullptr, 0, nullptr, nullptr
    );

    if (size <= 1) {
        return {};
    }

    std::string result(static_cast<size_t>(size), '\0');

    WideCharToMultiByte(
        CP_UTF8, 0,
        value.c_str(), -1,
        result.data(), size,
        nullptr, nullptr
    );

    result.resize(static_cast<size_t>(size - 1));
    return result;
}

std::string normalize_address(std::wstring input) {
    const std::string value = to_utf8(input);

    if (value.empty()) {
        return "https://www.google.com/";
    }

    if (value.find("://") != std::string::npos) {
        return value;
    }

    if (value.find(' ') != std::string::npos) {
        return "https://www.google.com/search?q=" + value;
    }

    return "https://" + value;
}

void navigate(BrowserState* state) {
    if (!state || !state->web_view || !state->address) {
        return;
    }

    const int length = GetWindowTextLengthW(state->address);

    std::wstring input(static_cast<size_t>(length) + 1, L'\0');

    GetWindowTextW(
        state->address,
        input.data(),
        length + 1
    );

    input.resize(static_cast<size_t>(length));

    const std::string address = normalize_address(input);

    WKURLRef url = WKURLCreateWithUTF8CString(
        address.c_str()
    );

    if (!url) {
        return;
    }

    WKPageLoadURL(
        WKViewGetPage(state->web_view),
        url
    );

    WKRelease(url);
}

void resize_browser(BrowserState* state) {
    if (!state || !state->window) {
        return;
    }

    RECT rect{};
    GetClientRect(state->window, &rect);

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    if (state->address) {
        SetWindowPos(
            state->address,
            nullptr,
            8, 8,
            width - 100, 28,
            SWP_NOZORDER
        );
    }

    HWND button = GetDlgItem(
        state->window,
        NAVIGATE_ID
    );

    if (button) {
        SetWindowPos(
            button,
            nullptr,
            width - 84, 8,
            76, 28,
            SWP_NOZORDER
        );
    }

    if (state->web_window) {
        SetWindowPos(
            state->web_window,
            nullptr,
            0, TOOLBAR_HEIGHT,
            width,
            height - TOOLBAR_HEIGHT,
            SWP_NOZORDER | SWP_SHOWWINDOW
        );
    }
}

LRESULT CALLBACK window_procedure(
    HWND window,
    UINT message,
    WPARAM w_param,
    LPARAM l_param
) {
    auto* state = reinterpret_cast<BrowserState*>(
        GetWindowLongPtrW(window, GWLP_USERDATA)
    );

    switch (message) {
    case WM_NCCREATE: {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(l_param);

        state = static_cast<BrowserState*>(create->lpCreateParams);

        state->window = window;

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(state)
        );

        return TRUE;
    }

    case WM_CREATE: {
        state->address = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"EDIT",
            L"https://www.google.com/",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            8, 8, 700, 28,
            window,
            reinterpret_cast<HMENU>(ADDRESS_ID),
            GetModuleHandleW(nullptr),
            nullptr
        );

        CreateWindowExW(
            0,
            L"BUTTON",
            L"Ir",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 8, 76, 28,
            window,
            reinterpret_cast<HMENU>(NAVIGATE_ID),
            GetModuleHandleW(nullptr),
            nullptr
        );

        WKPageConfigurationRef configuration =
            WKPageConfigurationCreate();

        if (!configuration) {
            MessageBoxW(
                window,
                L"No se pudo crear la configuración de WebKit.",
                L"Bacus Explorer",
                MB_ICONERROR
            );

            return -1;
        }

        RECT browser_rect{0, TOOLBAR_HEIGHT, 1200, 700};

        state->web_view = WKViewCreate(
            browser_rect,
            configuration,
            window
        );

        WKRelease(configuration);

        if (!state->web_view) {
            MessageBoxW(
                window,
                L"No se pudo inicializar WebKit.",
                L"Bacus Explorer",
                MB_ICONERROR
            );

            return -1;
        }

        state->web_window = WKViewGetWindow(
            state->web_view
        );

        WKViewSetIsInWindow(
            state->web_view,
            true
        );

        WKViewWindowAncestryDidChange(
            state->web_view
        );

        ShowWindow(state->web_window, SW_SHOW);

        navigate(state);
        resize_browser(state);

        return 0;
    }

    case WM_SIZE:
        resize_browser(state);
        return 0;

    case WM_COMMAND:
        if (LOWORD(w_param) == NAVIGATE_ID &&
            HIWORD(w_param) == BN_CLICKED) {
            navigate(state);
        }
        return 0;

    case WM_DESTROY:
        if (state && state->web_view) {
            WKPageClose(
                WKViewGetPage(state->web_view)
            );

            WKRelease(state->web_view);
            state->web_view = nullptr;
        }

        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(
            window,
            message,
            w_param,
            l_param
        );
    }
}

} // namespace

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int show_command
) {
    WNDCLASSEXW window_class{};

    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground =
        reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    window_class.lpszClassName = WINDOW_CLASS;

    if (!RegisterClassExW(&window_class)) {
        return 1;
    }

    BrowserState state{};

    HWND window = CreateWindowExW(
        0,
        WINDOW_CLASS,
        L"Bacus Explorer",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1200,
        800,
        nullptr,
        nullptr,
        instance,
        &state
    );

    if (!window) {
        return 1;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);

    MSG message{};

    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return static_cast<int>(message.wParam);
}

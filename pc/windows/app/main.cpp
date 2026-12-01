```cpp
#define UNICODE
#define _UNICODE

#include <windows.h>

#include <WebKit/WKView.h>
#include <WebKit/WKPage.h>
#include <WebKit/WKPageConfigurationRef.h>
#include <WebKit/WKURL.h>
#include <WebKit/WKString.h>
#include <WebKit/WKType.h>

#include "internal_pages.hpp"

#include <string>
#include <cctype>

namespace {

constexpr wchar_t WINDOW_CLASS[] = L"BacusExplorerWindows";

constexpr int ADDRESS_ID = 1001;
constexpr int NAVIGATE_ID = 1002;

constexpr int TOOLBAR_HEIGHT = 48;
constexpr int WINDOW_WIDTH = 1200;
constexpr int WINDOW_HEIGHT = 800;

struct BrowserState {
    HWND window = nullptr;
    HWND address = nullptr;
    HWND navigate_button = nullptr;
    HWND web_window = nullptr;

    WKViewRef web_view = nullptr;
};

// --------------------------------------------------
// UTF-16 TO UTF-8
// --------------------------------------------------

std::string to_utf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size <= 1) {
        return {};
    }

    std::string result(
        static_cast<size_t>(size),
        '\0'
    );

    WideCharToMultiByte(
        CP_UTF8,
        0,
        value.c_str(),
        -1,
        result.data(),
        size,
        nullptr,
        nullptr
    );

    result.resize(static_cast<size_t>(size - 1));

    return result;
}

// --------------------------------------------------
// URL ENCODING
// --------------------------------------------------

std::string encode_url_component(const std::string& input) {
    constexpr char HEX[] = "0123456789ABCDEF";

    std::string result;

    for (unsigned char character : input) {
        if (
            (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9') ||
            character == '-' ||
            character == '_' ||
            character == '.' ||
            character == '~'
        ) {
            result += static_cast<char>(character);
        } else {
            result += '%';
            result += HEX[character >> 4];
            result += HEX[character & 0x0F];
        }
    }

    return result;
}

// --------------------------------------------------
// ADDRESS NORMALIZATION
// --------------------------------------------------

std::string normalize_address(std::wstring input) {
    const auto first = input.find_first_not_of(L" \t\r\n");

    if (first == std::wstring::npos) {
        return "about:newtab";
    }

    const auto last = input.find_last_not_of(L" \t\r\n");

    input = input.substr(first, last - first + 1);

    const std::string value = to_utf8(input);

    if (value.empty()) {
        return "about:newtab";
    }

    // Páginas internas de Bacus Explorer.
    if (value.rfind("about:", 0) == 0) {
        return value;
    }

    // Esquemas explícitos.
    if (
        value.find("://") != std::string::npos ||
        value.rfind("mailto:", 0) == 0 ||
        value.rfind("file:", 0) == 0
    ) {
        return value;
    }

    // Servidor local.
    if (
        value == "localhost" ||
        value.rfind("localhost:", 0) == 0 ||
        value.rfind("localhost/", 0) == 0
    ) {
        return "http://" + value;
    }

    // Búsqueda con espacios.
    if (value.find_first_of(" \t\r\n") != std::string::npos) {
        return
            "https://www.google.com/search?q=" +
            encode_url_component(value);
    }

    // Dominio o dirección IP.
    if (value.find('.') != std::string::npos) {
        return "https://" + value;
    }

    // Palabra individual.
    return
        "https://www.google.com/search?q=" +
        encode_url_component(value);
}

// --------------------------------------------------
// INTERNAL PAGES
// --------------------------------------------------

bool navigate_internal_page(
    BrowserState* state,
    const std::string& uri
) {
    if (!state || !state->web_view) {
        return false;
    }

    if (uri.rfind("about:", 0) != 0) {
        return false;
    }

    const std::string html =
        bacus::app::create_internal_page_html(uri);

    WKStringRef html_string =
        WKStringCreateWithUTF8CString(html.c_str());

    if (!html_string) {
        return false;
    }

    WKPageLoadHTMLString(
        WKViewGetPage(state->web_view),
        html_string,
        nullptr
    );

    WKRelease(html_string);

    return true;
}

// --------------------------------------------------
// NAVIGATION
// --------------------------------------------------

void navigate(BrowserState* state) {
    if (
        !state ||
        !state->web_view ||
        !state->address
    ) {
        return;
    }

    const int length = GetWindowTextLengthW(
        state->address
    );

    std::wstring input(
        static_cast<size_t>(length) + 1,
        L'\0'
    );

    GetWindowTextW(
        state->address,
        input.data(),
        length + 1
    );

    input.resize(static_cast<size_t>(length));

    const std::string address =
        normalize_address(input);

    // Páginas internas.
    if (navigate_internal_page(state, address)) {
        return;
    }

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

// --------------------------------------------------
// RESIZE
// --------------------------------------------------

void resize_browser(BrowserState* state) {
    if (!state || !state->window) {
        return;
    }

    RECT rect{};

    GetClientRect(
        state->window,
        &rect
    );

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;

    const int address_width = width - 108;

    if (state->address) {
        SetWindowPos(
            state->address,
            nullptr,
            8,
            9,
            address_width > 100 ? address_width : 100,
            28,
            SWP_NOZORDER
        );
    }

    if (state->navigate_button) {
        SetWindowPos(
            state->navigate_button,
            nullptr,
            width - 92,
            9,
            84,
            28,
            SWP_NOZORDER
        );
    }

    if (state->web_window) {
        SetWindowPos(
            state->web_window,
            nullptr,
            0,
            TOOLBAR_HEIGHT,
            width,
            height > TOOLBAR_HEIGHT
                ? height - TOOLBAR_HEIGHT
                : 0,
            SWP_NOZORDER | SWP_SHOWWINDOW
        );
    }
}

// --------------------------------------------------
// WINDOW PROCEDURE
// --------------------------------------------------

LRESULT CALLBACK window_procedure(
    HWND window,
    UINT message,
    WPARAM w_param,
    LPARAM l_param
) {
    auto* state = reinterpret_cast<BrowserState*>(
        GetWindowLongPtrW(
            window,
            GWLP_USERDATA
        )
    );

    switch (message) {

    case WM_NCCREATE: {
        auto* create =
            reinterpret_cast<CREATESTRUCTW*>(l_param);

        state = static_cast<BrowserState*>(
            create->lpCreateParams
        );

        state->window = window;

        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(state)
        );

        return TRUE;
    }

    // ----------------------------------------------
    // CREATE
    // ----------------------------------------------

    case WM_CREATE: {
        state->address = CreateWindowExW(
            WS_EX_CLIENTEDGE,
            L"EDIT",
            L"about:newtab",
            WS_CHILD |
            WS_VISIBLE |
            ES_AUTOHSCROLL,
            8,
            9,
            900,
            28,
            window,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(ADDRESS_ID)
            ),
            GetModuleHandleW(nullptr),
            nullptr
        );

        state->navigate_button = CreateWindowExW(
            0,
            L"BUTTON",
            L"Ir",
            WS_CHILD |
            WS_VISIBLE |
            BS_PUSHBUTTON,
            0,
            9,
            84,
            28,
            window,
            reinterpret_cast<HMENU>(
                static_cast<INT_PTR>(NAVIGATE_ID)
            ),
            GetModuleHandleW(nullptr),
            nullptr
        );

        if (
            !state->address ||
            !state->navigate_button
        ) {
            return -1;
        }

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

        RECT browser_rect{
            0,
            TOOLBAR_HEIGHT,
            WINDOW_WIDTH,
            WINDOW_HEIGHT
        };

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

        if (!state->web_window) {
            MessageBoxW(
                window,
                L"No se pudo obtener la ventana de WebKit.",
                L"Bacus Explorer",
                MB_ICONERROR
            );

            WKRelease(state->web_view);
            state->web_view = nullptr;

            return -1;
        }

        WKViewSetIsInWindow(
            state->web_view,
            true
        );

        WKViewWindowAncestryDidChange(
            state->web_view
        );

        ShowWindow(
            state->web_window,
            SW_SHOW
        );

        resize_browser(state);

        navigate_internal_page(
            state,
            "about:newtab"
        );

        return 0;
    }

    // ----------------------------------------------
    // RESIZE
    // ----------------------------------------------

    case WM_SIZE:
        resize_browser(state);
        return 0;

    // ----------------------------------------------
    // NAVIGATION
    // ----------------------------------------------

    case WM_COMMAND:
        if (
            LOWORD(w_param) == NAVIGATE_ID &&
            HIWORD(w_param) == BN_CLICKED
        ) {
            navigate(state);
            return 0;
        }

        if (
            LOWORD(w_param) == ADDRESS_ID &&
            HIWORD(w_param) == EN_KILLFOCUS
        ) {
            return 0;
        }

        return 0;

    // ----------------------------------------------
    // ENTER IN ADDRESS BAR
    // ----------------------------------------------

    case WM_KEYDOWN:
        if (
            w_param == VK_RETURN &&
            GetFocus() == state->address
        ) {
            navigate(state);
            return 0;
        }
        break;

    // ----------------------------------------------
    // CLOSE
    // ----------------------------------------------

    case WM_DESTROY:
        if (state && state->web_view) {
            WKPageClose(
                WKViewGetPage(state->web_view)
            );

            WKRelease(state->web_view);

            state->web_view = nullptr;
            state->web_window = nullptr;
        }

        PostQuitMessage(0);
        return 0;

    case WM_NCDESTROY:
        SetWindowLongPtrW(
            window,
            GWLP_USERDATA,
            0
        );

        return DefWindowProcW(
            window,
            message,
            w_param,
            l_param
        );

    default:
        return DefWindowProcW(
            window,
            message,
            w_param,
            l_param
        );
    }

    return DefWindowProcW(
        window,
        message,
        w_param,
        l_param
    );
}

} // namespace

// ==================================================
// APPLICATION ENTRY POINT
// ==================================================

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

    window_class.hCursor = LoadCursorW(
        nullptr,
        IDC_ARROW
    );

    window_class.hbrBackground =
        reinterpret_cast<HBRUSH>(
            COLOR_WINDOW + 1
        );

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
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        nullptr,
        nullptr,
        instance,
        &state
    );

    if (!window) {
        return 1;
    }

    ShowWindow(
        window,
        show_command
    );

    UpdateWindow(window);

    MSG message{};

    while (
        GetMessageW(
            &message,
            nullptr,
            0,
            0
        ) > 0
    ) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return static_cast<int>(
        message.wParam
    );
}
```

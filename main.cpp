#include "app.h"

#include <stdexcept>

namespace {
constexpr wchar_t WindowClass[] = L"StuSysWindow";
constexpr int ClientWidth = 904;
constexpr int ClientHeight = 610;

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    try {
        if (message == WM_CREATE) {
            const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            auto* app = static_cast<App*>(creation->lpCreateParams);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->attach(window);
            return 0;
        }

        auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (app) {
            switch (message) {
            case WM_COMMAND: app->command(reinterpret_cast<HWND>(lParam), HIWORD(wParam)); return 0;
            case WM_NOTIFY: app->notify(*reinterpret_cast<const NMHDR*>(lParam)); return 0;
            case WM_DRAWITEM: app->draw(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam)); return TRUE;
            case DM_GETDEFID: return app->defaultButton();
            }
        }
        if (message == WM_CTLCOLORSTATIC) {
            const auto dc = reinterpret_cast<HDC>(wParam);
            SetBkColor(dc, RGB(248, 250, 253));
            SetTextColor(dc, RGB(25, 45, 67));
            return static_cast<LRESULT>(GetClassLongPtrW(window, GCLP_HBRBACKGROUND));
        }
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
    } catch (const InputError& error) {
        MessageBoxW(window, error.message.c_str(), WindowTitle, MB_OK | MB_ICONINFORMATION);
        return message == WM_CREATE ? -1 : 0;
    } catch (const std::exception&) {
        if (message == WM_CREATE) {
            return -1;
        }
        MessageBoxW(window, L"操作失败。请检查文件格式、读写权限和磁盘空间。", WindowTitle, MB_OK | MB_ICONERROR);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

std::filesystem::path dataDirectory()
{
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size()) {
        throw std::runtime_error("Cannot locate the executable");
    }
    executable.resize(length);
    return std::filesystem::path(executable).parent_path();
}

int run(HINSTANCE instance, int show, const std::filesystem::path& data)
{
    App app(loadGradeBook(data), data);
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    if (!InitCommonControlsEx(&controls)) {
        throw std::runtime_error("Cannot initialize the grade list");
    }
    const HBRUSH background = CreateSolidBrush(RGB(248, 250, 253));
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = background;
    windowClass.lpszClassName = WindowClass;
    const auto windowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT bounds{0, 0, ClientWidth, ClientHeight};
    AdjustWindowRect(&bounds, windowStyle, FALSE);
    const HWND window = RegisterClassW(&windowClass) ?
        CreateWindowExW(0, WindowClass, WindowTitle, windowStyle, CW_USEDEFAULT, CW_USEDEFAULT,
                        bounds.right - bounds.left, bounds.bottom - bounds.top, nullptr, nullptr,
                        instance, &app) : nullptr;
    if (!window) {
        DeleteObject(background);
        throw std::runtime_error("Cannot create the application window");
    }
    ShowWindow(window, show);

    MSG message{};
    int result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    DeleteObject(background);
    return result < 0 ? 1 : static_cast<int>(message.wParam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    HANDLE lock = INVALID_HANDLE_VALUE;
    try {
        const auto directory = dataDirectory();
        const auto lockPath = directory / L"grades.lock";
        lock = CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (lock == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION) {
            MessageBoxW(nullptr, L"相同目录下的成绩管理系统已打开。", WindowTitle, MB_OK | MB_ICONINFORMATION);
            return 1;
        }
        if (lock == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Cannot lock the grade book");
        }
        const int result = run(instance, show, directory / L"grades.dat");
        CloseHandle(lock);
        return result;
    } catch (...) {
        if (lock != INVALID_HANDLE_VALUE) {
            CloseHandle(lock);
        }
        MessageBoxW(nullptr, L"无法启动。请检查程序目录是否可写，以及 grades.dat 是否完整。",
                    WindowTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
}

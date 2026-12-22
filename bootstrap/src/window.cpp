#include "window.h"
#include "log.h"
#include "win.h"

#include <commctrl.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace boot::window
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        constexpr UINT kRefresh = WM_APP + 1, kShow = WM_APP + 2, kDialog = WM_APP + 3, kDone = WM_APP + 4, kHandOver = WM_APP + 5;
        constexpr int kText = 100, kBar = 101;
        // A start with nothing to do is over before this: no window flashes by.
        constexpr auto kPatience = std::chrono::seconds(3), kGamePatience = std::chrono::seconds(10);

        std::atomic<HWND> g_window{nullptr};
        HWND g_text = nullptr, g_bar = nullptr, g_cancel = nullptr;
        WNDPROC g_editProc = nullptr;
        int g_dialogs = 0; // open now (the window's thread)
        bool g_marquee = false;

        std::mutex g_mutex; // what follows
        std::string g_what = "Getting ready.", g_step;
        int g_percent = -1;
        bool g_canStop = true;
        Clock::time_point g_since = Clock::now(), g_showAt = Clock::now() + kPatience;

        // One window class for each folder: another install's window is not this one's.
        std::wstring className(const std::string &folder)
        {
            return L"SC3AccessProgress" + std::to_wstring(std::hash<std::string>{}(folder));
        }

        void setText(HWND control, const std::wstring &text)
        {
            std::wstring old(static_cast<size_t>(GetWindowTextLengthW(control)) + 1, L'\0');
            old.resize(static_cast<size_t>(GetWindowTextW(control, old.data(), static_cast<int>(old.size()))));
            if (old == text)
                return;
            // Where the reader is in the text stays.
            DWORD from = 0, to = 0;
            const bool edit = control == g_text;
            if (edit)
                SendMessageW(control, EM_GETSEL, reinterpret_cast<WPARAM>(&from), reinterpret_cast<LPARAM>(&to));
            SetWindowTextW(control, text.c_str());
            if (edit)
                SendMessageW(control, EM_SETSEL, from, to);
        }

        void refresh(HWND window)
        {
            std::string text, title;
            int percent;
            bool canStopNow;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                percent = g_percent;
                canStopNow = g_canStop;
                text = g_what;
                if (!g_step.empty())
                    text += "\r\n" + g_step + (percent >= 0 ? ", " + std::to_string(percent) + " percent." : ".");
                const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(Clock::now() - g_since).count();
                if (minutes > 0)
                    text += "\r\n" + std::to_string(minutes) + (minutes == 1 ? " minute so far." : " minutes so far.");
            }
            setText(g_text, wide(text));
            setText(window, caption((percent >= 0 ? std::to_wstring(percent) + L"% - " : std::wstring()) + kTitle));
            const bool marquee = percent < 0;
            if (marquee != g_marquee)
            {
                const LONG_PTR style = GetWindowLongPtrW(g_bar, GWL_STYLE);
                SetWindowLongPtrW(g_bar, GWL_STYLE, marquee ? style | PBS_MARQUEE : style & ~static_cast<LONG_PTR>(PBS_MARQUEE));
                SendMessageW(g_bar, PBM_SETMARQUEE, marquee, 0);
                g_marquee = marquee;
            }
            if (!marquee)
                SendMessageW(g_bar, PBM_SETPOS, static_cast<WPARAM>(percent), 0);
            // A button that is switched off while it has the focus leaves the keyboard nowhere.
            if (!canStopNow && GetFocus() == g_cancel)
                SetFocus(g_text);
            EnableWindow(g_cancel, canStopNow);
        }

        void showNow(HWND window)
        {
            if (IsWindowVisible(window))
                return;
            refresh(window);
            ShowWindow(window, SW_SHOWNORMAL);
            SetForegroundWindow(window);
            SetFocus(IsWindowEnabled(g_cancel) ? g_cancel : g_text);
        }

        void stopAsked(HWND window)
        {
            if (!IsWindowEnabled(g_cancel) || stopped())
                return;
            ++g_dialogs;
            const int answer = MessageBoxW(window,
                                           L"Stop now? The steps that are done are kept: start Play SC3 Access.exe again to go on from there.",
                                           caption().c_str(), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
            --g_dialogs;
            // (The game may have started meanwhile, and the window be gone.)
            if (answer != IDYES || !IsWindowVisible(window) || !IsWindowEnabled(g_cancel))
                return;
            sc3a::log::line("stopped by the player");
            stopRunning();
            ShowWindow(window, SW_HIDE);
        }

        // The text: Tab into it selects nothing, so a screen reader reads a line and not "selected".
        LRESULT CALLBACK editProc(HWND window, UINT message, WPARAM w, LPARAM l)
        {
            const LRESULT r = CallWindowProcW(g_editProc, window, message, w, l);
            return message == WM_GETDLGCODE ? r & ~static_cast<LRESULT>(DLGC_HASSETSEL) : r;
        }

        void build(HWND window)
        {
            const int dpi = static_cast<int>(GetDpiForSystem());
            auto px = [dpi](int n) { return MulDiv(n, dpi, 96); };
            NONCLIENTMETRICSW metrics{};
            metrics.cbSize = sizeof(metrics);
            SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
            const HFONT font = CreateFontIndirectW(&metrics.lfMessageFont);
            const HINSTANCE self = GetModuleHandleW(nullptr);
            auto control = [&](const wchar_t *type, const wchar_t *text, DWORD style, int id, int x, int y, int width, int height, DWORD extra = 0) {
                const HWND made = CreateWindowExW(extra, type, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(width), px(height), window,
                                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), self, nullptr);
                SendMessageW(made, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
                return made;
            };
            control(L"STATIC", L"&Status:", 0, -1, 16, 12, 468, 18); // the text's name, for a screen reader
            g_text = control(L"EDIT", L"", WS_TABSTOP | ES_MULTILINE | ES_READONLY, kText, 16, 34, 468, 78, WS_EX_CLIENTEDGE);
            g_bar = control(PROGRESS_CLASSW, L"Progress", 0, kBar, 16, 124, 468, 20);
            g_cancel = control(L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, 394, 158, 90, 28);
            SendMessageW(g_bar, PBM_SETRANGE32, 0, 100);
            g_editProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_text, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(editProc)));
        }

        LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM w, LPARAM l)
        {
            switch (message)
            {
            case WM_TIMER:
            {
                refresh(window);
                bool late;
                {
                    std::lock_guard<std::mutex> lock(g_mutex);
                    late = Clock::now() > g_showAt;
                }
                if (late && g_dialogs == 0 && !stopped())
                    showNow(window);
                return 0;
            }
            case kRefresh: refresh(window); return 0;
            case kShow:
                if (!stopped())
                    showNow(window);
                return 0;
            case kDialog:
                ++g_dialogs;
                (*reinterpret_cast<const std::function<void(HWND)> *>(l))(IsWindowVisible(window) ? window : nullptr);
                --g_dialogs;
                return 0;
            case kHandOver:
                // Only from us: a player who is in another program meanwhile stays there.
                if (GetForegroundWindow() == window || GetLastActivePopup(window) == GetForegroundWindow())
                    SetForegroundWindow(reinterpret_cast<HWND>(l));
                ShowWindow(window, SW_HIDE);
                if (const HWND question = GetLastActivePopup(window); question != window)
                    EndDialog(question, IDNO);
                return 0;
            case WM_ACTIVATE: // back from another program: the keyboard is where it was
                if (LOWORD(w) == WA_INACTIVE)
                    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(GetFocus()));
                else
                {
                    const HWND last = reinterpret_cast<HWND>(GetWindowLongPtrW(window, GWLP_USERDATA));
                    SetFocus(last != nullptr && IsWindowEnabled(last) ? last : g_text);
                }
                return 0;
            case WM_COMMAND:
                if (LOWORD(w) == IDCANCEL) // the button, or Escape
                    stopAsked(window);
                return 0;
            case WM_CLOSE: stopAsked(window); return 0; // Alt+F4
            case WM_CTLCOLORSTATIC:
                SetBkColor(reinterpret_cast<HDC>(w), GetSysColor(COLOR_WINDOW));
                SetTextColor(reinterpret_cast<HDC>(w), GetSysColor(COLOR_WINDOWTEXT));
                return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
            case kDone: DestroyWindow(window); return 0;
            case WM_DESTROY: PostQuitMessage(0); return 0;
            default: return DefWindowProcW(window, message, w, l);
            }
        }

        void post(UINT message)
        {
            if (const HWND window = g_window)
                PostMessageW(window, message, 0, 0);
        }
    }

    std::wstring caption(const std::wstring &words)
    {
        static const bool test = GetEnvironmentVariableW(L"SC3_ACCESS_TEST_WINDOW", nullptr, 0) != 0;
        return test ? L"TEST - " + words : words;
    }

    bool alreadyOpen(const std::string &folder)
    {
        const HWND other = FindWindowW(className(folder).c_str(), nullptr);
        if (other == nullptr || !IsWindowVisible(other))
            return false;
        SetForegroundWindow(GetLastActivePopup(other));
        // One that has just updated Access and started us in its place is closing: its window goes in a moment, and quitting for it would leave
        // nothing running. (One that starts the game only hides its window: that is still there.)
        for (int waited = 0; waited < 2000; waited += 50)
        {
            Sleep(50);
            if (!IsWindow(other))
                return false;
        }
        return true;
    }

    int run(const std::string &folder, const std::function<int()> &work)
    {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        const std::wstring name = className(folder);
        WNDCLASSW type{};
        type.lpfnWndProc = windowProc;
        type.hInstance = GetModuleHandleW(nullptr);
        type.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
        type.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));     // IDI_APPLICATION
        type.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        type.lpszClassName = name.c_str();
        RegisterClassW(&type);
        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        const int dpi = static_cast<int>(GetDpiForSystem());
        RECT r{0, 0, MulDiv(500, dpi, 96), MulDiv(200, dpi, 96)};
        AdjustWindowRect(&r, style, FALSE);
        const int width = r.right - r.left, height = r.bottom - r.top;
        const HWND window = CreateWindowExW(0, name.c_str(), caption().c_str(), style, (GetSystemMetrics(SM_CXSCREEN) - width) / 2,
                                            (GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height, nullptr, nullptr, type.hInstance, nullptr);
        if (window == nullptr) // the work matters more than its window
        {
            sc3a::log::line("no window (error %lu)", GetLastError());
            return work();
        }
        build(window);
        refresh(window);
        SetTimer(window, 1, 250, nullptr);
        g_window = window;
        int result = 1;
        std::thread worker([&] {
            result = work();
            PostMessageW(window, kDone, 0, 0);
        });
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0)
            if (!IsDialogMessageW(window, &m))
            {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        worker.join();
        g_window = nullptr;
        return result;
    }

    void show()
    {
        const HWND window = g_window;
        if (window == nullptr || IsWindowVisible(window) || stopped())
            return;
        SendMessageW(window, kShow, 0, 0);
        Sleep(700);
    }

    void status(const std::string &what)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_what = what;
            g_step.clear();
            g_percent = -1;
            g_since = Clock::now();
        }
        post(kRefresh);
    }

    void step(const std::string &text, int percent)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_step = text;
            g_percent = std::min(percent, 100);
        }
        post(kRefresh);
    }

    void canStop(bool yes)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_canStop = yes;
        }
        post(kRefresh);
    }

    void starting()
    {
        status("Starting Soulcalibur III.");
        std::lock_guard<std::mutex> lock(g_mutex);
        g_showAt = Clock::now() + kGamePatience;
    }

    void handOver(HWND game)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_showAt = Clock::time_point::max();
        }
        if (const HWND window = g_window)
            SendMessageW(window, kHandOver, 0, reinterpret_cast<LPARAM>(game));
    }

    void dialog(const std::function<void(HWND)> &show)
    {
        if (const HWND window = g_window)
            SendMessageW(window, kDialog, 0, reinterpret_cast<LPARAM>(&show));
        else
            show(nullptr);
    }
}

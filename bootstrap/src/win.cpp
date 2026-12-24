#include "win.h"
#include "dialog.h"
#include "log.h"
#include "window.h"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <commdlg.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <sstream>

namespace boot
{
    std::string exeFolder()
    {
        std::wstring buf(32768, L'\0');
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        buf.resize(n);
        const size_t slash = buf.find_last_of(L"\\/");
        return utf8(slash == std::wstring::npos ? L"." : buf.substr(0, slash));
    }

    bool isFile(const std::string &p)
    {
        const DWORD a = GetFileAttributesW(wide(p).c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    }

    bool makeDirs(const std::string &p)
    {
        const int r = SHCreateDirectoryExW(nullptr, wide(p).c_str(), nullptr);
        return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
    }

    std::string readFile(const std::string &p)
    {
        FILE *f = _wfopen(wide(p).c_str(), L"rb");
        if (!f)
            return {};
        std::string s;
        char buf[65536];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
            s.append(buf, n);
        std::fclose(f);
        return s;
    }

    bool writeFile(const std::string &p, const std::string &bytes)
    {
        FILE *f = _wfopen(wide(p).c_str(), L"wb");
        if (!f)
            return false;
        const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
        return std::fclose(f) == 0 && ok;
    }

    std::string join(const std::string &a, const std::string &b)
    {
        if (a.empty())
            return b;
        const char last = a.back();
        return (last == '\\' || last == '/') ? a + b : a + "\\" + b;
    }

    static std::string trim(const std::string &s)
    {
        const size_t b = s.find_first_not_of(" \t\r\n");
        if (b == std::string::npos)
            return {};
        const size_t e = s.find_last_not_of(" \t\r\n");
        return s.substr(b, e - b + 1);
    }

    std::map<std::string, std::string> readIni(const std::string &path)
    {
        std::map<std::string, std::string> out;
        std::istringstream in(readFile(path));
        std::string line;
        while (std::getline(in, line))
        {
            line = trim(line);
            if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[')
                continue;
            const size_t eq = line.find('=');
            if (eq != std::string::npos)
                out[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
        }
        return out;
    }

    bool writeIni(const std::string &path, const std::map<std::string, std::string> &values)
    {
        std::string text = "# Soulcalibur III Access: the setup's choices (Play SC3 Access.exe writes this file).\n";
        for (const auto &[k, v] : values)
            if (!v.empty()) // (looking a name up in the map leaves it there, empty)
                text += k + " = " + v + "\n";
        return writeFile(path, text);
    }

    int compareVersions(const std::string &a, const std::string &b)
    {
        auto parts = [](std::string s) {
            if (!s.empty() && (s[0] == 'v' || s[0] == 'V'))
                s.erase(0, 1);
            std::vector<long> v;
            std::istringstream in(s);
            std::string p;
            while (std::getline(in, p, '.'))
                v.push_back(std::strtol(p.c_str(), nullptr, 10));
            v.resize(4, 0);
            return v;
        };
        const auto x = parts(a), y = parts(b);
        return x < y ? -1 : x > y ? 1 : 0;
    }

    // ---- HTTPS (WinHTTP; redirects followed, GitHub's release downloads go to another host)

    namespace
    {
        struct Handle
        {
            HINTERNET h = nullptr;
            ~Handle()
            {
                if (h)
                    WinHttpCloseHandle(h);
            }
        };

        bool request(const std::string &url, const std::function<bool(const char *, size_t)> &sink,
                     const std::function<void(uint64_t, uint64_t)> &progress, std::string &error)
        {
            const std::wstring w = wide(url);
            URL_COMPONENTS c{};
            c.dwStructSize = sizeof(c);
            wchar_t host[256], path[4096];
            c.lpszHostName = host;
            c.dwHostNameLength = 256;
            c.lpszUrlPath = path;
            c.dwUrlPathLength = 4096;
            if (!WinHttpCrackUrl(w.c_str(), 0, 0, &c))
            {
                error = "bad address " + url;
                return false;
            }
            Handle session, connect, req;
            session.h = WinHttpOpen(L"SC3Access", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                    WINHTTP_NO_PROXY_BYPASS, 0);
            if (!session.h)
                session.h = WinHttpOpen(L"SC3Access", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                        WINHTTP_NO_PROXY_BYPASS, 0);
            if (session.h) // without these it can wait for minutes for a network that isn't there
                WinHttpSetTimeouts(session.h, 10000, 15000, 30000, 30000);
            if (session.h)
                connect.h = WinHttpConnect(session.h, host, c.nPort, 0);
            if (connect.h)
                req.h = WinHttpOpenRequest(connect.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
            const wchar_t *headers = L"Accept: application/vnd.github+json, application/octet-stream\r\n";
            if (!req.h || !WinHttpSendRequest(req.h, headers, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
                !WinHttpReceiveResponse(req.h, nullptr))
            {
                error = "could not reach " + utf8(host) + " (error " + std::to_string(GetLastError()) + ")";
                return false;
            }
            DWORD status = 0, size = sizeof(status);
            WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &size, WINHTTP_NO_HEADER_INDEX);
            if (status != 200)
            {
                error = utf8(host) + " answered " + std::to_string(status);
                return false;
            }
            uint64_t total = 0, done = 0;
            wchar_t len[32];
            DWORD lenSize = sizeof(len);
            if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, len, &lenSize,
                                    WINHTTP_NO_HEADER_INDEX))
                total = std::wcstoull(len, nullptr, 10);
            std::vector<char> buf(1 << 16);
            for (;;)
            {
                DWORD got = 0;
                if (!WinHttpReadData(req.h, buf.data(), static_cast<DWORD>(buf.size()), &got))
                {
                    error = "the download broke off (error " + std::to_string(GetLastError()) + ")";
                    return false;
                }
                if (got == 0)
                    break;
                if (stopped())
                {
                    error = "stopped";
                    return false;
                }
                if (!sink(buf.data(), got))
                {
                    error = "could not write the download";
                    return false;
                }
                done += got;
                if (progress)
                    progress(done, total);
            }
            if (total != 0 && done != total)
            {
                error = "the download is incomplete";
                return false;
            }
            return true;
        }
    }

    bool httpGet(const std::string &url, std::string &body, std::string &error)
    {
        body.clear();
        return request(url, [&](const char *p, size_t n) { body.append(p, n); return true; }, nullptr, error);
    }

    bool httpDownload(const std::string &url, const std::string &path, const std::function<void(uint64_t, uint64_t)> &progress,
                      std::string &error)
    {
        const std::string part = path + ".part";
        FILE *f = _wfopen(wide(part).c_str(), L"wb");
        if (!f)
        {
            error = "could not write " + part;
            return false;
        }
        const bool ok = request(url, [&](const char *p, size_t n) { return std::fwrite(p, 1, n, f) == n; }, progress, error);
        std::fclose(f);
        if (!ok || !MoveFileExW(wide(part).c_str(), wide(path).c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            DeleteFileW(wide(part).c_str());
            if (ok)
                error = "could not rename " + part;
            return false;
        }
        return true;
    }

    std::string sha256File(const std::string &path)
    {
        FILE *f = _wfopen(wide(path).c_str(), L"rb");
        if (!f)
            return {};
        BCRYPT_ALG_HANDLE alg = nullptr;
        BCRYPT_HASH_HANDLE hash = nullptr;
        std::string out;
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
            BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0)
        {
            std::vector<unsigned char> buf(1 << 20);
            size_t n;
            bool ok = true;
            while (ok && (n = std::fread(buf.data(), 1, buf.size(), f)) > 0)
                ok = BCryptHashData(hash, buf.data(), static_cast<ULONG>(n), 0) == 0;
            unsigned char digest[32];
            if (ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0)
            {
                char hex[65];
                for (int i = 0; i < 32; ++i)
                    std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
                out.assign(hex, 64);
            }
        }
        if (hash)
            BCryptDestroyHash(hash);
        if (alg)
            BCryptCloseAlgorithmProvider(alg, 0);
        std::fclose(f);
        return out;
    }

    // ---- processes

    namespace
    {
        std::wstring quote(const std::wstring &a)
        {
            if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos)
                return a;
            std::wstring q = L"\"";
            size_t slashes = 0;
            for (wchar_t ch : a)
            {
                if (ch == L'\\')
                    ++slashes;
                else
                {
                    q.append(ch == L'"' ? slashes * 2 + 1 : slashes, L'\\');
                    slashes = 0;
                }
                q += ch;
            }
            q.append(slashes * 2, L'\\');
            return q + L"\"";
        }

        std::wstring commandLine(const std::string &program, const std::vector<std::string> &args)
        {
            std::wstring cmd = quote(wide(program));
            for (const auto &a : args)
                cmd += L" " + quote(wide(a));
            return cmd;
        }

        // The current environment with `env` set over it, as CreateProcessW wants it.
        std::wstring environment(const std::map<std::string, std::string> &env)
        {
            std::map<std::wstring, std::wstring, bool (*)(const std::wstring &, const std::wstring &)> vars(
                [](const std::wstring &a, const std::wstring &b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
            if (wchar_t *block = GetEnvironmentStringsW())
            {
                for (const wchar_t *p = block; *p; p += wcslen(p) + 1)
                {
                    const std::wstring e = p;
                    const size_t eq = e.find(L'=', 1);
                    if (eq != std::wstring::npos)
                        vars[e.substr(0, eq)] = e.substr(eq + 1);
                }
                FreeEnvironmentStringsW(block);
            }
            for (const auto &[k, v] : env)
                vars[wide(k)] = wide(v);
            std::wstring out;
            for (const auto &[k, v] : vars)
                out += k + L"=" + v + L'\0';
            return out + L'\0';
        }
    }

    namespace
    {
        std::atomic<bool> g_stopped{false};
        std::mutex g_jobMutex;
        HANDLE g_job = nullptr; // holds the program run() waits for and all it starts
    }

    bool stopped() { return g_stopped; }

    void stopRunning()
    {
        std::lock_guard<std::mutex> lock(g_jobMutex);
        g_stopped = true;
        if (g_job != nullptr)
            TerminateJobObject(g_job, 1);
    }

    int run(const std::string &program, const std::vector<std::string> &args, const std::string &cwd,
            const std::function<void(const std::string &)> &onLine, const std::map<std::string, std::string> &env)
    {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE readEnd = nullptr, writeEnd = nullptr;
        if (!CreatePipe(&readEnd, &writeEnd, &sa, 0))
            return -1;
        SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = writeEnd;
        si.hStdError = writeEnd;
        si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION pi{};
        std::wstring cmd = commandLine(program, args);
        std::wstring block = environment(env);
        const std::wstring wcwd = wide(cwd);
        // In a job, which ends with us: no compiler stays behind, however this program ends.
        const HANDLE job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
        BOOL ok = FALSE;
        {
            std::lock_guard<std::mutex> lock(g_jobMutex);
            ok = !g_stopped && CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                                              CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, block.data(),
                                              cwd.empty() ? nullptr : wcwd.c_str(), &si, &pi);
            if (ok)
            {
                AssignProcessToJobObject(job, pi.hProcess);
                ResumeThread(pi.hThread);
                g_job = job;
            }
        }
        CloseHandle(writeEnd);
        if (!ok)
        {
            CloseHandle(readEnd);
            CloseHandle(job);
            return -1;
        }
        std::string pending;
        char buf[4096];
        DWORD got = 0;
        while (ReadFile(readEnd, buf, sizeof(buf), &got, nullptr) && got > 0)
        {
            pending.append(buf, got);
            size_t nl;
            while ((nl = pending.find('\n')) != std::string::npos)
            {
                std::string line = pending.substr(0, nl);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                pending.erase(0, nl + 1);
                if (onLine)
                    onLine(line);
            }
        }
        if (!pending.empty() && onLine)
            onLine(pending);
        CloseHandle(readEnd);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        {
            std::lock_guard<std::mutex> lock(g_jobMutex);
            g_job = nullptr;
        }
        CloseHandle(job);
        return static_cast<int>(code);
    }

    namespace
    {
        struct Looked
        {
            DWORD process;
            HWND found;
        };

        // The process' window, once it can be seen.
        HWND windowOf(DWORD process)
        {
            Looked l{process, nullptr};
            EnumWindows(
                [](HWND w, LPARAM p) -> BOOL {
                    Looked &look = *reinterpret_cast<Looked *>(p);
                    DWORD owner = 0;
                    GetWindowThreadProcessId(w, &owner);
                    if (owner != look.process || !IsWindowVisible(w))
                        return TRUE;
                    look.found = w;
                    return FALSE;
                },
                reinterpret_cast<LPARAM>(&l));
            return l.found;
        }
    }

    bool runAndWait(const std::string &program, const std::vector<std::string> &args, const std::string &cwd,
                    const std::map<std::string, std::string> &env, uint32_t &exitCode, std::string &error)
    {
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring cmd = commandLine(program, args);
        std::wstring block = environment(env);
        const std::wstring wcwd = wide(cwd);
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT, block.data(),
                            cwd.empty() ? nullptr : wcwd.c_str(), &si, &pi))
        {
            error = "could not start " + program + " (error " + std::to_string(GetLastError()) + ")";
            return false;
        }
        AllowSetForegroundWindow(pi.dwProcessId);
        while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT)
        {
            if (const HWND game = windowOf(pi.dwProcessId))
            {
                window::handOver(game);
                break;
            }
            if (stopped()) // no window ever came, and the player gave up
                TerminateProcess(pi.hProcess, 0);
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        exitCode = code;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }

    bool start(const std::string &program, const std::vector<std::string> &args, const std::string &cwd)
    {
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring cmd = commandLine(program, args);
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, wide(cwd).c_str(), &si, &pi))
            return false;
        AllowSetForegroundWindow(pi.dwProcessId);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }

    // ---- dialogs (standard ones: screen readers read them as they are)

    // What was shown and answered, in the log on one line: a player's report has no picture of it.
    static void note(const char *what, std::string text)
    {
        std::replace(text.begin(), text.end(), '\n', ' ');
        sc3a::log::line("%s: %s", what, text.c_str());
    }

    void message(const std::string &text, bool error)
    {
        if (stopped())
            return;
        note(error ? "error shown" : "shown", text);
        window::dialog([&](HWND owner) {
            MessageBoxW(owner, wide(text).c_str(), window::caption().c_str(), MB_OK | MB_SETFOREGROUND | (error ? MB_ICONERROR : MB_ICONINFORMATION));
        });
    }

    Answer ask(const std::string &text, bool withCancel)
    {
        if (stopped())
            return Answer::No;
        note("asked", text);
        int r = IDNO;
        window::dialog([&](HWND owner) {
            r = MessageBoxW(owner, wide(text).c_str(), window::caption().c_str(),
                            (withCancel ? MB_YESNOCANCEL : MB_YESNO) | MB_ICONQUESTION | MB_SETFOREGROUND);
        });
        const Answer answer = r == IDYES ? Answer::Yes : r == IDNO ? Answer::No : Answer::Cancel;
        note("answer", answer == Answer::Yes ? "Yes" : answer == Answer::No ? "No" : "Cancel");
        return answer;
    }

    namespace
    {
        struct Texts
        {
            std::wstring question, label, text;
        };

        // Tab into the text selects nothing, so a screen reader reads a line and not "selected".
        LRESULT CALLBACK readProc(HWND window, UINT message, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR)
        {
            const LRESULT r = DefSubclassProc(window, message, w, l);
            return message == WM_GETDLGCODE ? r & ~static_cast<LRESULT>(DLGC_HASSETSEL) : r;
        }

        INT_PTR CALLBACK textDialog(HWND window, UINT message, WPARAM w, LPARAM l)
        {
            if (message == WM_INITDIALOG)
            {
                const Texts &t = *reinterpret_cast<const Texts *>(l);
                SetWindowTextW(window, window::caption().c_str());
                SetDlgItemTextW(window, kQuestion, t.question.c_str());
                SetDlgItemTextW(window, kLabel, t.label.c_str());
                SetDlgItemTextW(window, kReadText, t.text.c_str());
                SetWindowSubclass(GetDlgItem(window, kReadText), readProc, 1, 0);
                SetForegroundWindow(window);
                SetFocus(GetDlgItem(window, IDYES)); // as in a message box: the question is read, and Shift+Tab goes to the text
                return FALSE;
            }
            if (message != WM_COMMAND || (LOWORD(w) != IDYES && LOWORD(w) != IDNO && LOWORD(w) != IDCANCEL))
                return FALSE;
            EndDialog(window, LOWORD(w));
            return TRUE;
        }
    }

    Answer askWithText(const std::string &question, const std::string &label, const std::string &text)
    {
        if (stopped())
            return Answer::No;
        std::string lines;
        for (const char c : text)
            lines += c == '\n' ? std::string("\r\n") : std::string(1, c);
        const Texts texts{wide(question), wide(label), wide(lines)};
        INT_PTR r = -1;
        window::dialog([&](HWND owner) {
            r = DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kTextDialog), owner, textDialog, reinterpret_cast<LPARAM>(&texts));
        });
        if (r <= 0) // it could not be shown: the question matters more than the text
        {
            sc3a::log::line("no dialog with a text (error %lu)", GetLastError());
            return ask(question, true);
        }
        note("asked", question);
        note("with the text", text);
        const Answer answer = r == IDYES ? Answer::Yes : r == IDNO ? Answer::No : Answer::Cancel;
        note("answer", answer == Answer::Yes ? "Yes" : answer == Answer::No ? "No" : "Cancel");
        return answer;
    }

    std::string pickDisc(const std::string &startFolder)
    {
        if (stopped())
            return {};
        std::vector<wchar_t> file(32768, L'\0');
        OPENFILENAMEW o{};
        o.lStructSize = sizeof(o);
        o.lpstrFilter = L"Disc images (*.iso, *.cue, *.bin)\0*.iso;*.cue;*.bin\0All files\0*.*\0";
        o.lpstrFile = file.data();
        o.nMaxFile = static_cast<DWORD>(file.size());
        const std::wstring start = wide(startFolder);
        o.lpstrInitialDir = start.empty() ? nullptr : start.c_str();
        const std::wstring title = window::caption(L"Choose your Soulcalibur III disc image");
        o.lpstrTitle = title.c_str();
        o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
        bool picked = false;
        window::dialog([&](HWND owner) {
            o.hwndOwner = owner;
            picked = GetOpenFileNameW(&o) != 0;
        });
        return picked ? utf8(file.data()) : std::string();
    }

    std::vector<std::string> knownFolders()
    {
        std::vector<std::string> out;
        for (const KNOWNFOLDERID *id : {&FOLDERID_Downloads, &FOLDERID_Desktop, &FOLDERID_Documents})
        {
            PWSTR p = nullptr;
            if (SHGetKnownFolderPath(*id, 0, nullptr, &p) == S_OK)
                out.push_back(utf8(p));
            CoTaskMemFree(p);
        }
        return out;
    }

    std::vector<std::string> listFiles(const std::string &folder)
    {
        std::vector<std::string> out;
        WIN32_FIND_DATAW d;
        HANDLE h = FindFirstFileW(wide(join(folder, "*")).c_str(), &d);
        if (h == INVALID_HANDLE_VALUE)
            return out;
        do
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                out.push_back(utf8(d.cFileName));
        while (FindNextFileW(h, &d));
        FindClose(h);
        return out;
    }
}

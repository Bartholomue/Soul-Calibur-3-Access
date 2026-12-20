#include "log.h"
#include "utf.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>

#include <windows.h>

namespace sc3a::log
{
    namespace
    {
        std::mutex g_mutex;
        FILE *g_file = nullptr;
    }

    void open(const std::string &folder, const std::string &name)
    {
        std::unique_lock<std::mutex> lock(g_mutex);
        if (g_file != nullptr)
            return;
        const std::time_t t = std::time(nullptr);
        std::tm tm{};
        localtime_s(&tm, &t);
        char when[32];
        std::strftime(when, sizeof when, "_%Y-%m-%d_%H-%M-%S", &tm);
        const std::wstring logs = wide(folder) + L"Log";
        CreateDirectoryW(logs.c_str(), nullptr);
        // Never over another session's: two started in the same second are told apart by a number.
        const std::wstring path = logs + L"\\" + wide(name + when);
        for (int n = 1; g_file == nullptr && n < 10; ++n)
            g_file = _wfopen((path + (n == 1 ? L"" : L"_" + std::to_wstring(n)) + L".log").c_str(), L"wx");
        lock.unlock();
        line("%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    }

    void close()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_file)
            std::fclose(g_file);
        g_file = nullptr;
    }

    void line(const char *format, ...)
    {
        using namespace std::chrono;
        const auto now = system_clock::now();
        const std::time_t t = system_clock::to_time_t(now);
        const int ms = static_cast<int>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
        std::tm tm{};
        localtime_s(&tm, &t);
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_file == nullptr)
            return;
        std::fprintf(g_file, "%02d:%02d:%02d.%03d ", tm.tm_hour, tm.tm_min, tm.tm_sec, ms);
        va_list args;
        va_start(args, format);
        std::vfprintf(g_file, format, args);
        va_end(args);
        std::fputc('\n', g_file);
        std::fflush(g_file);
    }
}

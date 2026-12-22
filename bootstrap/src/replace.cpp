#include "replace.h"
#include "win.h"

#include <filesystem>
#include <vector>

namespace boot
{
    namespace fs = std::filesystem;

    namespace
    {
        constexpr const wchar_t *kOld = L".old";

        fs::path aside(const fs::path &file)
        {
            fs::path to = file;
            to += kOld;
            return to;
        }
    }

    bool replaceFiles(const std::string &fresh, const std::string &root, std::string &error)
    {
        struct Move
        {
            fs::path to;
            bool replaced, placed; // what was there is set aside; the new one is there, or a part of it
        };
        std::vector<Move> done;
        std::error_code ec;
        const fs::path from = wide(fresh), into = wide(root);
        std::vector<fs::path> files; // listed first: they are moved away below
        for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) && !ec)
                files.push_back(it->path());
        if (ec || files.empty())
        {
            error = ec ? "the new files could not be listed" : "there are no new files";
            return false;
        }
        for (const fs::path &file : files)
        {
            const fs::path to = into / file.lexically_relative(from);
            fs::create_directories(to.parent_path(), ec);
            Move m{to, fs::exists(to, ec), false};
            if (m.replaced)
            {
                fs::remove(aside(to), ec);
                fs::rename(to, aside(to), ec);
                if (ec)
                    m.replaced = false;
            }
            if (!ec)
            {
                m.placed = true;
                fs::copy_file(file, to, ec);
            }
            done.push_back(m);
            if (!ec)
                continue;
            error = utf8(to.wstring()) + " could not be replaced";
            for (auto it = done.rbegin(); it != done.rend(); ++it)
            {
                std::error_code back;
                if (it->placed)
                    fs::remove(it->to, back);
                if (it->replaced)
                    fs::rename(aside(it->to), it->to, back);
            }
            return false;
        }
        return true;
    }

    void clearOld(const std::string &root)
    {
        std::error_code ec;
        const auto clear = [&](const fs::path &file) {
            if (file.extension() == kOld)
                fs::remove(file, ec);
        };
        const fs::path top = wide(root), access = top / L"SC3Access";
        for (const wchar_t *name : {L"Play SC3 Access.exe.old", L"SC3 Access README.txt.old", L"SC3 Access CHANGELOG.txt.old"})
            clear(top / name);
        std::vector<fs::path> files;
        for (fs::recursive_directory_iterator it(access, ec), end; !ec && it != end; it.increment(ec))
        {
            if (it.depth() == 0 && (it->path().filename() == L"Log" || it->path().filename() == L"download"))
                it.disable_recursion_pending();
            else if (it->is_regular_file(ec))
                files.push_back(it->path());
        }
        for (const fs::path &file : files)
            clear(file);
    }
}

// Play SC3 Access.exe: gets the original SoulCaliburIII_Recomp release, keeps it up to date, builds the game from the
// player's disc, puts the Access plugin into it, and starts it with SC3Access.dll.
//
// Layout beside this exe:
//   SC3Access\                SC3Access.dll, prism.dll, plugin\sc3_access.dll (for the game's plugins folder), access.ini, Log, download
//   SoulCaliburIII_Recomp\    the release, unzipped as it is (source\, kit\, its launcher) with its own build\ and game\:
//                             the folders the recomp's own launcher uses, so either can play the same build
// access.ini may name another recomp folder (recomp = <folder>, or --recomp <folder> once): an existing install.
//
// Questions and errors are standard message boxes (screen readers read them). Long work has a window (window.cpp): its text,
// its progress bar and Cancel; the progress is said through Prism as well.
//
//   Play SC3 Access.exe [--recomp <folder>] [--no-update] [--build-only] [--rebuild]
#include "changes.h"
#include "disc.h"
#include "log.h"
#include "overlay.h"
#include "replace.h"
#include "settings.h"
#include "version.h"
#include "speech.h"
#include "uptodate.h"
#include "win.h"
#include "window.h"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <filesystem>
#include <regex>

using namespace boot;
namespace slog = sc3a::log;
namespace speech = sc3a::speech;

namespace
{
    constexpr const char *kAccessVersion = SC3_ACCESS_VERSION;
    constexpr const char *kAccessRepo = "Bartholomue/Soul-Calibur-3-Access", *kAccessZip = "SoulCalibur3Access";
    constexpr const char *kRecompRepo = "TheBozos/SoulCaliburIII_Recomp";
    constexpr const char *kRecompFolder = "SoulCaliburIII_Recomp";
    constexpr const char *kOldestRecomp = "0.9.0"; // SELECT + R3 is its settings window's since then, and our descriptions are of what it draws (faces, Color Edit)
    constexpr const char *kPlugin = "sc3_access.dll"; // loader/

    struct Paths
    {
        std::string root, access, ini, download;
        std::string recomp, source, python, game, build, gameExe, elf, iso;

        void setRecomp(const std::string &r)
        {
            recomp = r;
            source = join(r, "source");
            python = join(join(r, "kit"), "python\\python.exe");
            game = join(r, "game");
            build = join(r, "build");
            gameExe = join(game, "sc3.exe");
            elf = join(game, "sc3_boot.elf");
            iso = join(game, "disc.iso");
        }
    };

    struct Release
    {
        std::string title;   // whose: "Soulcalibur III Recomp"
        std::string version; // without the v
        std::string zipUrl, shaUrl, zipName;
        std::string sha; // GitHub's own SHA-256 of the zip, for a release without a .sha256 file (ours)
        uint64_t zipSize = 0;
        bool found = false;
    };

    void say(const std::string &s, bool interrupt = true)
    {
        speech::say(s, interrupt);
    }

    // Work that takes a while: shown in our window, then said.
    void task(const std::string &s)
    {
        window::status(s);
        window::show();
        say(s, false);
    }

    std::string lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    std::string installedVersion(const Paths &p)
    {
        return readIni(join(p.source, "release.ini"))["version"];
    }

    // GitHub's latest release of a repository: its version and the zip <name>-<version>.zip, with its .sha256 or GitHub's own.
    Release latestRelease(const char *repo, const char *name, const char *title, std::string &error)
    {
        Release r;
        r.title = title;
        std::string body;
        if (!httpGet(std::string("https://api.github.com/repos/") + repo + "/releases/latest", body, error))
            return r;
        std::smatch m;
        if (std::regex_search(body, m, std::regex(R"re("tag_name"\s*:\s*"v?([^"]+)")re")))
            r.version = m[1];
        // Each file of the release has a size and a digest, then its address: the address' last part is the file's name.
        const std::string zip = std::string(name) + "-" + r.version + ".zip";
        const std::regex field(R"re("(size|digest|browser_download_url)"\s*:\s*"?([^",}\s]+))re");
        uint64_t size = 0;
        std::string digest;
        for (auto it = std::sregex_iterator(body.begin(), body.end(), field); it != std::sregex_iterator(); ++it)
        {
            const std::string value = (*it)[2], file = value.substr(value.rfind('/') + 1);
            if ((*it)[1] == "size")
                size = std::strtoull(value.c_str(), nullptr, 10), digest.clear();
            else if ((*it)[1] == "digest")
                digest = value.rfind("sha256:", 0) == 0 ? value.substr(7) : std::string();
            else if (file == zip)
                r.zipName = zip, r.zipUrl = value, r.zipSize = size, r.sha = digest;
            else if (file == zip + ".sha256")
                r.shaUrl = value;
        }
        r.found = !r.version.empty() && !r.zipUrl.empty() && (!r.shaUrl.empty() || r.sha.size() == 64);
        if (!r.found)
            error = "the latest release has no Windows zip";
        return r;
    }

    // What the versions after this one, up to that release, change: from its changelog. Empty when it can't be had.
    std::string changesIn(const Release &r)
    {
        std::string changelog, error;
        if (!httpGet(std::string("https://raw.githubusercontent.com/") + kAccessRepo + "/v" + r.version + "/CHANGELOG.md", changelog, error))
        {
            slog::line("the changelog: %s", error.c_str());
            return {}; // what came of it would pass for all of the changes
        }
        return changesBetween(changelog, kAccessVersion, r.version);
    }

    // Once, for a disc that Access isn't made for: OK turns it off, in settings.ini. (A game started without us is told by the DLL.)
    void warnOfRegion(bool supported)
    {
        if (supported || stopped() || !sc3a::settings::on(sc3a::settings::RegionWarning))
            return;
        message("Soulcalibur III Access is designed for the USA disc, and yours is another one. The menus speak, but fights have no added sounds, "
                "and less is read.\n\nThis warning is shown only once.");
        if (!stopped())
            sc3a::settings::set(sc3a::settings::RegionWarning, 0);
    }

    // Downloads the release's zip and checks it against its .sha256; the zip's path, or empty.
    std::string downloadRelease(const Paths &p, const Release &r)
    {
        makeDirs(p.download);
        const std::string zip = join(p.download, r.zipName), sha = zip + ".sha256";
        std::string error;
        if (!r.shaUrl.empty() && !httpDownload(r.shaUrl, sha, nullptr, error))
        {
            slog::line("download %s: %s", r.shaUrl.c_str(), error.c_str());
            message("The checksum of " + r.title + " " + r.version + " could not be downloaded: " + error, true);
            return {};
        }
        const std::string want = lower(r.shaUrl.empty() ? r.sha : readFile(sha).substr(0, 64));
        if (!isFile(zip) || sha256File(zip) != want)
        {
            task("Downloading " + r.title + " " + r.version + ".");
            int lastTenth = -1;
            const bool ok = httpDownload(r.zipUrl, zip, [&](uint64_t done, uint64_t total) {
                if (total == 0)
                    return;
                window::step(std::to_string(done >> 20) + " of " + std::to_string(total >> 20) + " MB",
                             static_cast<int>(done * 100 / total));
                const int tenth = static_cast<int>(done * 10 / total);
                if (tenth != lastTenth && tenth > 0 && tenth < 10)
                    say(std::to_string(tenth * 10) + " percent", false);
                lastTenth = tenth;
            }, error);
            if (!ok)
            {
                slog::line("download %s: %s", r.zipUrl.c_str(), error.c_str());
                message(r.title + " could not be downloaded: " + error, true);
                return {};
            }
            slog::line("downloaded %s", zip.c_str());
        }
        const std::string got = sha256File(zip);
        if (got != want)
        {
            slog::line("%s: SHA-256 %s, the release says %s", zip.c_str(), got.c_str(), want.c_str());
            DeleteFileW(wide(zip).c_str());
            message("The download of " + r.title + " is damaged (its checksum does not match). Start again to "
                    "download it again.", true);
            return {};
        }
        return zip;
    }

    // Windows' own tar (bsdtar, since Windows 10 1803) reads zips; another tar.exe on PATH (Git's GNU tar) does not.
    bool unpack(const std::string &zip, const std::string &into)
    {
        std::string out;
        wchar_t sys[MAX_PATH];
        const UINT n = GetSystemDirectoryW(sys, MAX_PATH);
        const std::string tar = n > 0 && n < MAX_PATH ? join(utf8(std::wstring(sys, n)), "tar.exe") : std::string("tar.exe");
        const int code = run(tar, {"-xf", zip, "-C", into}, into, [&](const std::string &l) { out += l + "\n"; });
        if (code != 0)
            slog::line("tar exit %d: %s", code, out.c_str());
        return code == 0;
    }

    // A newer Access over this one. True: the files are the new version's, which has to be started in our place.
    bool updateAccess(const Paths &p, const Release &r)
    {
        const std::string zip = downloadRelease(p, r);
        if (zip.empty())
            return false;
        window::status("Installing the update.");
        window::canStop(false);
        const std::string fresh = join(p.download, "new"), files = join(fresh, kAccessZip);
        std::error_code ec;
        std::filesystem::remove_all(wide(fresh), ec);
        std::string error;
        bool ok = makeDirs(fresh) && unpack(zip, fresh);
        if (!ok || !isFile(join(files, "Play SC3 Access.exe")) || !isFile(join(files, "SC3Access\\SC3Access.dll")))
            ok = false, error = "it could not be unpacked";
        else
            ok = replaceFiles(files, p.root, error);
        std::filesystem::remove_all(wide(fresh), ec);
        DeleteFileW(wide(zip).c_str());
        window::canStop(true);
        if (!ok)
            message("The update could not be installed: " + error + ". The version you had is still there.", true);
        else
            slog::line("replaced by Access %s", r.version.c_str());
        return ok;
    }

    // A new install: the zip unpacked beside this exe (its top folder is SoulCaliburIII_Recomp).
    bool install(const Paths &p, const Release &r)
    {
        const std::string zip = downloadRelease(p, r);
        if (zip.empty())
            return false;
        task("Unpacking.");
        window::canStop(false); // half of it would pass for an install
        const bool ok = unpack(zip, p.root);
        window::canStop(true);
        if (!ok || !isFile(join(p.source, "release.ini")))
        {
            message("Soulcalibur III Recomp could not be unpacked.", true);
            return false;
        }
        slog::line("installed the recomp %s in %s", r.version.c_str(), p.recomp.c_str());
        DeleteFileW(wide(zip).c_str()); // 140 MB, and not needed again (the recomp's updater deletes its own)
        DeleteFileW(wide(zip + ".sha256").c_str());
        return true;
    }

    // An update over an install: the recomp's own updater (it checks the zip again, keeps build\, game\ and saves).
    bool update(const Paths &p, const Release &r)
    {
        const std::string zip = downloadRelease(p, r);
        if (zip.empty())
            return false;
        if (r.shaUrl.empty() && !writeFile(zip + ".sha256", r.sha)) // the updater reads it from a file
            slog::line("%s.sha256 could not be written", zip.c_str());
        task("Installing the update.");
        window::canStop(false);
        std::string last;
        const int code = run(p.python, {"-I", "-X", "utf8", join(p.source, "scripts\\apply_update.py"), "--zip", zip, "--sha256",
                                        zip + ".sha256", "--version", r.version, "--install", p.recomp},
                             p.recomp, [&](const std::string &l) {
                                 slog::line("apply_update: %s", l.c_str());
                                 if (l.rfind("error ", 0) == 0)
                                     last = l.substr(6);
                             });
        window::canStop(true);
        if (code != 0)
        {
            message("The update could not be installed: " + (last.empty() ? "exit " + std::to_string(code) : last) +
                        ". The version you had is still there.",
                    true);
            return false;
        }
        return true;
    }

    // Our plugin in the game's plugins folder, the one of this version; nothing is built for it.
    bool putPlugin(const Paths &p)
    {
        const std::string from = join(join(p.access, "plugin"), kPlugin), folder = join(p.game, "plugins"), to = join(folder, kPlugin);
        const std::string want = readFile(from);
        if (want.empty())
        {
            message("SC3Access\\plugin\\sc3_access.dll is missing: copy the whole of Soulcalibur III Access again.", true);
            return false;
        }
        if (readFile(to) == want)
            return true;
        if (!makeDirs(folder) || !writeFile(to, want))
        {
            message("Speech could not be added to the game: " + to + " could not be written. Is the game still running?", true);
            return false;
        }
        slog::line("plugin: %s", to.c_str());
        return true;
    }

    // sc3_build.py --check on a file: true when it is a Soulcalibur III disc this recomp builds.
    bool checkDisc(const Paths &p, const std::string &disc, std::string &what)
    {
        what.clear();
        const int code = run(p.python, {"-I", "-X", "utf8", join(p.source, "scripts\\sc3_build.py"), "--check", "--disc", disc},
                             p.recomp, [&](const std::string &l) {
                                 if (l.rfind("OK ", 0) == 0)
                                     what = l.substr(3);
                                 else if (l.rfind("ERROR ", 0) == 0)
                                     what = l.substr(6);
                             });
        slog::line("disc check %s: exit %d, %s", disc.c_str(), code, what.c_str());
        return code == 0;
    }

    // The disc: the one chosen before, one found in the usual folders, or one the player picks.
    // what: what sc3_build.py calls it, "USA disc (SLUS-21216)".
    std::string findDisc(const Paths &p, std::map<std::string, std::string> &ini, std::string &what)
    {
        if (!ini["disc"].empty() && isFile(ini["disc"]) && checkDisc(p, ini["disc"], what))
            return ini["disc"];
        std::vector<std::string> folders = {p.root, p.recomp};
        for (const auto &f : knownFolders())
            folders.push_back(f);
        for (const auto &folder : folders)
            for (const auto &name : listFiles(folder))
            {
                const std::string l = lower(name), type = l.size() > 4 ? l.substr(l.size() - 4) : "";
                if (type != ".iso" && type != ".cue")
                    continue;
                // The game's name, or the start of its number on the American, European or Korean disc.
                const auto names = {"soul", "sc3", "slus", "sces", "scka"};
                if (std::none_of(names.begin(), names.end(), [&](const char *n) { return l.find(n) != std::string::npos; }))
                    continue;
                const std::string path = join(folder, name);
                if (checkDisc(p, path, what))
                {
                    say("Found your disc: " + what);
                    return path;
                }
            }
        for (;;)
        {
            message("Soulcalibur III Access needs your own Soulcalibur III disc image: the USA, European or Korean release "
                    "(an .iso file, or a .cue with its .bin). Choose it in the next window.");
            const std::string picked = pickDisc(knownFolders().empty() ? p.root : knownFolders()[0]);
            if (picked.empty())
                return {};
            if (checkDisc(p, picked, what))
                return picked;
            if (ask("That file is not a Soulcalibur III disc this game can be built from: " + what + ". Choose another?") !=
                Answer::Yes)
                return {};
        }
    }

    // sc3_build.py with spoken progress; true when the game is ready.
    bool build(const Paths &p, const std::string &disc, bool redo)
    {
        std::vector<std::string> args = {"-I", "-X", "utf8", join(p.source, "scripts\\sc3_build.py")};
        if (!disc.empty())
            args.insert(args.end(), {"--disc", disc});
        args.insert(args.end(), {"--out", p.build, "--game", p.game});
        if (redo)
            args.insert(args.end(), {"--redo", "recompile"});
        // A step is spoken once it has run for 2 s: steps whose inputs did not change finish in milliseconds, and a
        // start with nothing to build stays quiet.
        using clock = std::chrono::steady_clock;
        std::mutex mutex;
        std::string pending;   // the step announcement not yet spoken
        clock::time_point pendingSince{};
        std::string stepText;  // in our window
        auto lastSpoken = clock::now() - std::chrono::hours(1);
        std::string error;
        int stepsSpoken = 0;
        std::atomic<bool> running{true};
        std::thread speaker([&] {
            while (running)
            {
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    if (!pending.empty() && clock::now() - pendingSince > std::chrono::seconds(2))
                    {
                        say(pending, false);
                        pending.clear();
                        ++stepsSpoken;
                        lastSpoken = clock::now();
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        });
        const int code = run(p.python, args, p.recomp, [&](const std::string &l) {
            slog::line("build: %s", l.c_str());
            std::smatch m;
            std::lock_guard<std::mutex> lock(mutex);
            if (std::regex_match(l, m, std::regex(R"(PROGRESS (\S+) (\d+)/(\d+) (.*))")))
            {
                pending = "Step " + std::string(m[2]) + " of " + std::string(m[3]) + ": " + std::string(m[4]) + ".";
                pendingSince = clock::now();
                stepText = "Step " + std::string(m[2]) + " of " + std::string(m[3]) + ": " + std::string(m[4]);
                window::step(stepText);
            }
            else if (std::regex_match(l, m, std::regex(R"(DONE (\S+) .*)")))
                pending.clear();
            else if (std::regex_match(l, m, std::regex(R"(PERCENT (\S+) (\d+))")))
            {
                window::step(stepText, std::atoi(m[2].str().c_str()));
                if (pending.empty() && clock::now() - lastSpoken > std::chrono::seconds(20))
                {
                    say(std::string(m[2]) + " percent", false);
                    lastSpoken = clock::now();
                }
            }
            else if (std::regex_match(l, m, std::regex(R"(ERROR (\S+) (.*))")))
                error = std::string(m[1]) + ": " + std::string(m[2]);
        });
        running = false;
        speaker.join();
        if (code == 0 && !isFile(p.gameExe))
            error = "there is no " + p.gameExe;
        if (code != 0 || !error.empty())
        {
            message("The game could not be built (" + (error.empty() ? "exit " + std::to_string(code) : error) +
                        "). The details are in " + join(p.build, "logs") + ".",
                    true);
            return false;
        }
        if (stepsSpoken > 0)
            say("The game is built.");
        return true;
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    Paths p;
    p.root = exeFolder();
    p.access = join(p.root, "SC3Access");
    p.ini = join(p.access, "access.ini");
    p.download = join(p.access, "download");
    if (window::alreadyOpen(p.root)) // started again while it is at work: that window is in front now, and the log is its own
        return 0;
    makeDirs(p.access);
    slog::open(join(p.access, ""), "launch");
    slog::line("Play SC3 Access %s", kAccessVersion);
    speech::start(p.access + "\\");

    std::vector<std::string> args;
    for (int i = 1; i < __argc; ++i)
        args.push_back(utf8(__wargv[i]));
    bool noUpdate = false, buildOnly = false, rebuild = false, selftest = false;
    auto ini = readIni(p.ini);
    const std::string knownFolder = ini["recomp"];
    for (size_t i = 0; i < args.size(); ++i)
    {
        if (args[i] == "--recomp" && i + 1 < args.size())
            ini["recomp"] = args[++i];
        else if (args[i] == "--no-update")
            noUpdate = true;
        else if (args[i] == "--build-only")
            buildOnly = true;
        else if (args[i] == "--rebuild")
            rebuild = true;
        else if (args[i] == "--selftest")
            selftest = true;
    }
    // The recomp: --recomp / access.ini recomp=; else this folder, when Access was dropped into a recomp install
    // (beside SC3 Launcher.exe and source\); else SoulCaliburIII_Recomp\ here (downloaded into it when missing).
    if (!ini["recomp"].empty())
        p.setRecomp(ini["recomp"]);
    else if (isFile(join(join(p.root, "source"), "scripts\\sc3_build.py")))
        p.setRecomp(p.root);
    else
        p.setRecomp(join(p.root, kRecompFolder));
    slog::line("recomp folder %s", p.recomp.c_str());

    auto finish = [&](int code) {
        writeIni(p.ini, ini);
        speech::stop();
        slog::close();
        return code;
    };

    if (selftest) // no dialogs, no downloads: what would be done, in the log
    {
        std::string err;
        const Release own = latestRelease(kAccessRepo, kAccessZip, "Soulcalibur III Access", err);
        slog::line("selftest: latest Access %s zip %s (%llu bytes) sha %s %s", own.version.c_str(), own.zipUrl.c_str(),
                   static_cast<unsigned long long>(own.zipSize), own.sha.c_str(), err.c_str());
        const Release r = latestRelease(kRecompRepo, kRecompFolder, "Soulcalibur III Recomp", err);
        slog::line("selftest: latest %s zip %s (%llu bytes) sha %s %s", r.version.c_str(), r.zipUrl.c_str(),
                   static_cast<unsigned long long>(r.zipSize), r.shaUrl.c_str(), err.c_str());
        slog::line("selftest: installed recomp %s", installedVersion(p).c_str());
        Sleep(1500); // the speech thread picks its backend
        slog::line("selftest: speech backend %s", speech::backendName().c_str());
        speech::stop();
        slog::close();
        return 0;
    }

    return window::run(p.root, [&]() -> int {
        sc3a::settings::load(join(p.access, ""));
        // 0. Access itself: a newer one takes our place, and is started instead of us. First, as it may want a newer recomp.
        clearOld(p.root);
        if (!noUpdate && !buildOnly && sc3a::settings::on(sc3a::settings::UpdateAccess))
        {
            window::status("Looking for a newer Soulcalibur III Access.");
            std::string why;
            const Release own = latestRelease(kAccessRepo, kAccessZip, "Soulcalibur III Access", why);
            slog::line("latest Access: %s %s", own.found ? own.version.c_str() : "-", why.c_str());
            if (own.found && compareVersions(own.version, kAccessVersion) > 0)
            {
                const std::string question = "Soulcalibur III Access " + own.version + " is out (you have " + kAccessVersion +
                                             ").\n\nUpdate now? Yes updates, and your settings are kept. No keeps your version, and stops looking for updates: to turn "
                                             "that on again, see Advanced in the settings of Soulcalibur III Access. Cancel asks again next time.";
                const std::string changes = changesIn(own);
                const Answer a = changes.empty() ? ask(question, true) : askWithText(question, "&Changes:", changes);
                if (stopped()) // (the answer isn't the player's then)
                    return finish(1);
                if (a == Answer::No)
                    sc3a::settings::set(sc3a::settings::UpdateAccess, 0);
                else if (a == Answer::Yes && updateAccess(p, own))
                {
                    finish(0);
                    if (start(join(p.root, "Play SC3 Access.exe"), args, p.root))
                        return 0;
                    message("The update is installed. Start Play SC3 Access.exe again.");
                    return 0;
                }
            }
            if (stopped())
                return finish(1);
        }
        // 1. The recomp: installed, or downloaded now; updated when GitHub has a newer one.
        // With the settings' "Automatically update game engine" off, GitHub is asked only when there is no recomp, or one older
        // than kOldestRecomp.
        std::string have = installedVersion(p), error;
        Release latest;
        const bool tooOld = !have.empty() && compareVersions(have, kOldestRecomp) < 0;
        const bool needed = have.empty() || tooOld;
        if (!noUpdate && (needed || sc3a::settings::on(sc3a::settings::UpdateEngine)))
        {
            window::status("Looking for a newer Soulcalibur III Recomp.");
            latest = latestRelease(kRecompRepo, kRecompFolder, "Soulcalibur III Recomp", error);
            slog::line("latest recomp: %s %s", latest.found ? latest.version.c_str() : "-", error.c_str());
        }
        if (stopped())
            return finish(1);
        const std::string missing = noUpdate ? ". Start Soulcalibur III Access without --no-update to download it."
                                             : ", and GitHub could not be asked for it (" + error + "). Check the internet connection and start again.";
        if (have.empty())
        {
            if (p.recomp != join(p.root, kRecompFolder))
            {
                ini["recomp"] = knownFolder; // a wrong --recomp isn't kept: every later start would fail too
                message("The recomp folder " + p.recomp + " has no release in it.", true);
                return finish(1);
            }
            if (!latest.found)
            {
                message(std::string("Soulcalibur III Recomp is not installed") + missing, true);
                return finish(1);
            }
            const std::string mb = std::to_string((latest.zipSize + (1 << 19)) >> 20);
            if (ask("Soulcalibur III Access plays Soulcalibur III Recomp, the free PC version of the game made by The Bozos. "
                    "It is not installed yet.\n\nDownload Soulcalibur III Recomp " + latest.version + " (" + mb +
                    " MB) from its GitHub page now?") != Answer::Yes)
                return finish(1);
            if (!install(p, latest))
                return finish(1);
            have = installedVersion(p);
        }
        else if (tooOld)
        {
            const std::string why = std::string("This version of Soulcalibur III Access needs Soulcalibur III Recomp ") + kOldestRecomp +
                                    " or newer, and you have " + have;
            if (!latest.found || compareVersions(latest.version, kOldestRecomp) < 0)
            {
                message(why + missing, true);
                return finish(1);
            }
            if (ask(why + ".\n\nUpdate to " + latest.version + " now? It takes about 15 minutes, and your saves are kept. No closes "
                          "Soulcalibur III Access.") != Answer::Yes ||
                !update(p, latest))
                return finish(1);
            have = installedVersion(p);
        }
        // (skip_version: written up to 0.8.3, when Cancel skipped a version for good.)
        else if (latest.found && compareVersions(latest.version, have) > 0 && ini["skip_version"] != latest.version)
        {
            const Answer a = ask("Soulcalibur III Recomp " + latest.version + " is out (you have " + have +
                                 ").\n\nUpdate now? Yes updates, which takes about 15 minutes. No keeps your version, and stops looking "
                                 "for updates: to turn that on again, see Advanced in the settings of Soulcalibur III Access. Cancel asks "
                                 "again next time.",
                                 true);
            if (stopped()) // (the answer isn't the player's then)
                return finish(1);
            if (a == Answer::Yes && update(p, latest))
                have = installedVersion(p);
            else if (a == Answer::No)
                sc3a::settings::set(sc3a::settings::UpdateEngine, 0);
            if (stopped())
                return finish(1);
        }
        slog::line("recomp %s", have.c_str());

        // 2. What versions up to 0.8.3 wrote into the recomp's source is taken out: the plugin has its place.
        bool changed = false;
        if (!overlay::remove(p.source, changed, error))
        {
            message("The recomp's source could not be put back as it was (" + error + ").", true);
            return finish(1);
        }
        if (changed)
            slog::line("an older version's overlay taken out of the source");

        // 3. The disc and the build. A game that is up to date is started as it is; sc3_build.py would skip its steps too,
        // but not in a folder that was renamed. --rebuild and --build-only always run it.
        const bool built = isFile(p.gameExe) && isFile(p.iso);
        std::string disc, what;
        if (!built)
        {
            window::status("Looking for your disc image.");
            disc = findDisc(p, ini, what);
            if (disc.empty())
                return finish(1);
            ini["disc"] = disc;
            if (!buildOnly)
                warnOfRegion(supportedDisc(what)); // before the 20 minutes of the build
        }
        if (built && !changed && !rebuild && !buildOnly && gameUpToDate(p.source, p.game, p.build))
            slog::line("the game is up to date: not built");
        else
        {
            if (!built)
                task("Building the game from your disc. The first time takes about 20 minutes.");
            else if (!sameRelease(p.source, p.game)) // (an update nearly always has the textures converted again)
                task("Building the updated game. This can take about 15 minutes.");
            else if (changed)
                task(moved(p.build) ? "Building the game again, as its folder has moved. This can take about 15 minutes."
                                    : "Bringing the game up to date. This takes a minute or two.");
            else
                window::status("Bringing the game up to date.");
            if (!build(p, disc, rebuild))
            {
                // After an update that couldn't be built the game of before is still there, and can be played.
                const std::string old = readIni(join(p.game, "built_from.ini"))["version"];
                if (stopped() || buildOnly || !built || !whole(p.build) || compareVersions(old, kOldestRecomp) < 0 ||
                    ask("The game you had before, from Soulcalibur III Recomp " + old + ", is still there. Play it now? The next start tries to build the new one again.") != Answer::Yes)
                    return finish(1);
                slog::line("playing the game of before, %s", old.c_str());
            }
        }
        if (!putPlugin(p))
            return finish(1);
        if (buildOnly)
            return finish(0);
        warnOfRegion(supportedGame(readFile(join(p.game, "sc3_build.json"))));
        if (stopped())
            return finish(1);

        // 4. Play.
        window::starting();
        say(std::string("Soulcalibur III Access ") + kAccessVersion, false); // it starts, and this is the version: the game then says only the keys
        const std::string dll = join(p.access, "SC3Access.dll");
        uint32_t code = 0;
        if (!runAndWait(p.gameExe, {"--elf", p.elf, "--iso", p.iso}, p.game, {{"SC3_ACCESS_DLL", dll}, {"SC3_ACCESS_LAUNCHED", "1"}}, code, error))
        {
            message("The game could not be started: " + error, true);
            return finish(1);
        }
        char hex[16];
        std::snprintf(hex, sizeof(hex), "0x%X", code);
        slog::line("the game ended: exit %s", hex);
        if (code >= 0x80000000u) // one of Windows' own codes: a crash
        {
            message(std::string("Soulcalibur III stopped unexpectedly (error ") + hex + ").", true);
            return finish(1);
        }
        return finish(0);
    });
}

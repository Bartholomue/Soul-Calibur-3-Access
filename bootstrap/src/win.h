// Windows helpers for Play SC3 Access.exe: text, files, ini, HTTP, SHA-256, processes, dialogs.
#pragma once

#include "utf.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace boot
{
    using sc3a::utf8;
    using sc3a::wide;

    std::string exeFolder();
    bool isFile(const std::string &path);
    bool makeDirs(const std::string &path);
    std::string readFile(const std::string &path);
    bool writeFile(const std::string &path, const std::string &bytes);
    std::string join(const std::string &a, const std::string &b);

    // name = value lines (release.ini, built_from.ini, access.ini); '#' starts a comment.
    std::map<std::string, std::string> readIni(const std::string &path);
    bool writeIni(const std::string &path, const std::map<std::string, std::string> &values);

    // "0.4.1" or "v0.4.1" -> comparable; -1 a < b, 0 equal, 1 a > b.
    int compareVersions(const std::string &a, const std::string &b);

    // HTTPS GET. progress(done, total) (total 0 when unknown); false: error set.
    bool httpGet(const std::string &url, std::string &body, std::string &error);
    bool httpDownload(const std::string &url, const std::string &path, const std::function<void(uint64_t, uint64_t)> &progress,
                      std::string &error);
    std::string sha256File(const std::string &path); // lower-case hex, empty on error

    // The player has had enough: the program run() is waiting for ends, with all it started, and so does a download.
    // From then on run() starts nothing, no dialog opens, and stopped() is true.
    void stopRunning();
    bool stopped();

    // Runs a program hidden, each stdout/stderr line to onLine; the exit code, or -1 if it could not start.
    int run(const std::string &program, const std::vector<std::string> &args, const std::string &cwd,
            const std::function<void(const std::string &)> &onLine, const std::map<std::string, std::string> &env = {});
    // Starts the game and waits for it to end; our window goes when the game's comes. False: it did not start, error set.
    bool runAndWait(const std::string &program, const std::vector<std::string> &args, const std::string &cwd,
                    const std::map<std::string, std::string> &env, uint32_t &exitCode, std::string &error);

    // Starts a program and doesn't wait for it: the new version of this one.
    bool start(const std::string &program, const std::vector<std::string> &args, const std::string &cwd);

    enum class Answer { Yes, No, Cancel };
    void message(const std::string &text, bool error = false);
    Answer ask(const std::string &text, bool withCancel = false);
    // Yes, No or Cancel, with a text to read through under the question: a read-only field of several lines, named by its label.
    Answer askWithText(const std::string &question, const std::string &label, const std::string &text);
    // The common Open dialog for a disc image; empty when cancelled.
    std::string pickDisc(const std::string &startFolder);
    std::vector<std::string> knownFolders(); // Downloads, Desktop, Documents
    std::vector<std::string> listFiles(const std::string &folder); // names, no folders
}

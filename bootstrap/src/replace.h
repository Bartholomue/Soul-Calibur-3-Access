// A newer Soulcalibur III Access put in the place of this one, while this one runs.
#pragma once

#include <string>

namespace boot
{
    // Puts every file under `fresh` in its place under `root`, and nothing else is touched (settings.ini, access.ini, Log, the recomp).
    // Windows lets a program that runs be renamed, not overwritten: each file replaced is set aside as "<name>.old" first. When one
    // can't be, all are put back as they were: false, error set.
    bool replaceFiles(const std::string &fresh, const std::string &root, std::string &error);

    // Deletes what the last replacement set aside, at the next start: beside this exe, and in SC3Access\ but for its Log and download folders.
    void clearOld(const std::string &root);
}

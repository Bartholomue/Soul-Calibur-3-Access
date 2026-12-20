// The logs (the DLL's "SC3Access", the bootstrapper's "launch"): what was said and why, timestamped, flushed as it goes
// (a bug report needs it). Each session has a file of its own, SC3Access\Log\SC3Access_2026-12-13_19-36-05.log, and none is
// ever written over or deleted (the user's wish, 2026-12-13).
#pragma once

#include <string>

namespace sc3a::log
{
    void open(const std::string &folder, const std::string &name); // folder: UTF-8, with its last slash; Log is made in it
    void close();
    void line(const char *format, ...) __attribute__((format(printf, 1, 2)));
}

// The bootstrapper's own window, for work that takes a while: what is being done in words (a text a screen reader can go
// through), a progress bar, and Cancel. It is shown once there is such work, or when a start takes long, and goes away when
// the game's window comes. The work runs on a thread of its own, so the window always answers.
#pragma once

#include <functional>
#include <string>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace boot::window
{
    inline constexpr const wchar_t *kTitle = L"Soulcalibur III Access"; // the window's, and every dialog's
    // A title as it is shown. With SC3_ACCESS_TEST_WINDOW set, which only our tests do, "TEST - " comes first: a test's dialog once
    // passed for the player's own (2026-12-19).
    std::wstring caption(const std::wstring &words = kTitle);

    // True when this bootstrapper (the one in this folder) has its window open already: it is brought to the front.
    bool alreadyOpen(const std::string &folder);

    // Runs the work on another thread and the window on this one; the work's result.
    int run(const std::string &folder, const std::function<int()> &work);

    // For the work's thread:
    void show(); // now; returns once a screen reader has had the time to say the window's name
    void status(const std::string &what); // the first line; the step is cleared
    void step(const std::string &text, int percent = -1); // the second line and the bar; -1: how far is not known
    void canStop(bool yes); // false while stopping half-way would leave a broken install
    void starting(); // the game is starting: its window comes soon
    void handOver(HWND game); // the game's window is there: it gets the focus, and ours goes

    // Tab into this text field selects nothing, so a screen reader reads a line and not "selected".
    void readByLine(HWND text);

    // Any thread: runs it on the window's thread, where its dialogs belong; owner is the window when it is shown.
    void dialog(const std::function<void(HWND owner)> &show);
}

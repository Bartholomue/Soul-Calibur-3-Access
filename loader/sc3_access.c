/* sc3_access.dll: what Soulcalibur III Recomp loads from its game\plugins folder. It finds SC3Access.dll, which does the
 * work and has its settings, its logs and prism.dll beside it, and hands it the recomp's plugin interface.
 *
 * Looked for: the file SC3_ACCESS_DLL names (Play SC3 Access.exe and the tests set it); else SC3Access\SC3Access.dll one
 * folder above sc3.exe's (Access unzipped into the recomp's folder), then two above (the recomp downloaded into a folder of
 * its own beside SC3Access). So the recomp's own launcher starts the game with speech too.
 * Not found, or refused: the recomp says so in its log and plays without speech. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "sc3_plugin.h"

#include <wchar.h>

#define LONG_PATH 4096

static HMODULE load(const wchar_t *path)
{
    /* SC3Access.dll's own folder first for what it needs. */
    return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES
               ? NULL
               : LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
}

static HMODULE find(void)
{
    static const wchar_t kName[] = L"\\SC3Access\\SC3Access.dll";
    static wchar_t path[LONG_PATH + 32];
    DWORD n = GetEnvironmentVariableW(L"SC3_ACCESS_DLL", path, LONG_PATH);
    if (n > 0 && n < LONG_PATH)
        return load(path);
    n = GetModuleFileNameW(NULL, path, LONG_PATH);
    if (n == 0 || n >= LONG_PATH)
        return NULL;
    for (int up = 0; up < 3; ++up)
    {
        wchar_t *slash = wcsrchr(path, L'\\');
        if (slash == NULL)
            return NULL;
        *slash = L'\0';
        if (up == 0) /* sc3.exe's own folder */
            continue;
        wcscpy(slash, kName);
        HMODULE found = load(path);
        if (found != NULL)
            return found;
        *slash = L'\0';
    }
    return NULL;
}

SC3_PLUGIN_EXPORT int sc3_plugin_start(const sc3_host *host)
{
    HMODULE access = find();
    if (access == NULL)
    {
        host->log("Soulcalibur III Access: SC3Access\\SC3Access.dll was not found, or could not be loaded");
        return 1;
    }
    union /* a function's address isn't an object's */
    {
        FARPROC found;
        sc3_plugin_start_fn start;
    } entry;
    entry.found = GetProcAddress(access, "sc3_plugin_start");
    if (entry.found == NULL)
    {
        host->log("Soulcalibur III Access: this SC3Access.dll is too old for this game");
        return 1;
    }
    return entry.start(host);
}

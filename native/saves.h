// A copy of the saved games each time that the game opens with the mod.
//
// They go to "Documents\My Games\KINGDOM HEARTS III\GummiMulti", a folder for each time, outside the
// one that Steam uploads. The last copies are kept. What has not changed since the one before is not
// written again: both copies share the file on the disk.
#pragma once
#include "apart.h"
#include <set>
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <atomic>
#include <string>
#include <vector>

namespace saves {
static std::atomic<const char *> state{"none"}; // none, ok, failed
static const size_t KEEP = 5;

struct File { std::wstring name; FILETIME when; uint64_t size; };

static void list(const std::wstring &root, const std::wstring &inside, std::vector<File> &out) {
    WIN32_FIND_DATAW found;
    HANDLE all = FindFirstFileW((root + inside + L"*").c_str(), &found);
    if (all == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring name = found.cFileName;
        if (name == L"." || name == L".." || name == L"Crashes" || name == L"Config" || name == L"Logs") continue;
        if (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) list(root, inside + name + L"\\", out);
        else out.push_back({inside + name, found.ftLastWriteTime, (uint64_t(found.nFileSizeHigh) << 32) | found.nFileSizeLow});
    } while (FindNextFileW(all, &found));
    FindClose(all);
}

static void folders(const std::wstring &path) { // of a file, one after another
    for (size_t at = path.find(L'\\', 3); at != std::wstring::npos; at = path.find(L'\\', at + 1)) CreateDirectoryW(path.substr(0, at).c_str(), nullptr);
}

// Only the names that `copy` gives: a date like 2026-12-28 01.30.05
static bool ours(const std::wstring &name) {
    const std::wstring shape = L"0000-00-00 00.00.00";
    if (name.size() != shape.size()) return false;
    for (size_t i = 0; i < shape.size(); i++) if (shape[i] == L'0' ? name[i] < L'0' || name[i] > L'9' : name[i] != shape[i]) return false;
    return true;
}

static const char *copy(const std::wstring &from, const std::wstring &to) {
    std::vector<File> now;
    list(from, L"", now);
    if (now.empty()) return "none";

    std::vector<std::wstring> before;
    WIN32_FIND_DATAW found;
    HANDLE all = FindFirstFileW((to + L"*").c_str(), &found);
    if (all != INVALID_HANDLE_VALUE) {
        do if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && ours(found.cFileName)) before.push_back(found.cFileName); while (FindNextFileW(all, &found));
        FindClose(all);
    }
    std::sort(before.begin(), before.end());

    std::vector<File> old;
    std::wstring last = before.empty() ? L"" : to + before.back() + L"\\";
    if (!last.empty()) list(last, L"", old);
    auto same = [&](const File &file) {
        for (const File &one : old) if (one.name == file.name) return one.size == file.size && !CompareFileTime(&one.when, &file.when);
        return false;
    };
    if (old.size() == now.size() && std::all_of(now.begin(), now.end(), same)) return "same";

    SYSTEMTIME time; GetLocalTime(&time);
    wchar_t name[32]; swprintf(name, 32, L"%04d-%02d-%02d %02d.%02d.%02d", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    std::wstring place = to + name + L"\\";
    for (const File &file : now) {
        folders(place + file.name);
        bool shared = same(file) && CreateHardLinkW((place + file.name).c_str(), (last + file.name).c_str(), nullptr);
        if (!shared && !CopyFileW((from + file.name).c_str(), (place + file.name).c_str(), TRUE)) return "failed";
    }
    // The oldest ones make room, only after the new one is complete.
    for (size_t i = 0; i + KEEP <= before.size(); i++) {
        std::vector<File> gone;
        std::wstring root = to + before[i] + L"\\";
        list(root, L"", gone);
        for (const File &file : gone) DeleteFileW((root + file.name).c_str());
        for (const File &file : gone)
            for (size_t at = file.name.rfind(L'\\'); at != std::wstring::npos; at = at ? file.name.rfind(L'\\', at - 1) : std::wstring::npos)
                RemoveDirectoryW((root + file.name.substr(0, at)).c_str());
        RemoveDirectoryW(root.c_str());
    }
    return "ok";
}

// Whoever plays together for the first time goes on from their own games.
[[maybe_unused]] static const char *seed(const std::wstring &from, const std::wstring &to) {
    std::vector<File> mine, theirs;
    list(from, L"", mine);
    list(to, L"", theirs);
    // Each Steam account of this computer has its own folder, and starts when it first plays.
    auto account = [](const File &file) { return file.name.substr(0, file.name.find(L'\\')); };
    std::set<std::wstring> started;
    for (const File &file : theirs) started.insert(account(file));
    for (const File &file : mine) {
        if (file.name.find(L"\\SaveGames\\") == std::wstring::npos || started.count(account(file))) continue;
        folders(to + file.name);
        if (!CopyFileW((from + file.name).c_str(), (to + file.name).c_str(), TRUE)) return "failed";
    }
    return "ok";
}

// When the mod opens, before the game reads its list of saved games. The game reads it once:
// changing them later would leave the names of ones over the files of others. So it is never undone.
[[maybe_unused]] static void keep() {
    if (apart::on) return;
    wchar_t documents[MAX_PATH];
    state = "failed";
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, documents))) return;
    std::wstring game = std::wstring(documents) + L"\\My Games\\KINGDOM HEARTS III\\", ours = game + L"GummiMulti\\";
    if (copy(game + L"Steam\\", ours) == std::string("failed") || copy(ours + L"together\\", ours + L"together before\\") == std::string("failed")
        || seed(game + L"Steam\\", ours + L"together\\") != std::string("ok") || !apart::ready()) return;
    apart::on = true;
    state = "ok";
}
}

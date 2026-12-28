// The saved games with the mod are other ones. While it is on, what the game reads and writes in
// "My Games\KINGDOM HEARTS III\Steam\<account>\SaveGames" is in "...\GummiMulti\together\<account>\SaveGames"
// and the ones of playing alone are not touched. It only changes the names of the files that the game asks
// Windows for, in the game's own table of functions of Windows.
#pragma once
#include <windows.h>
#include <atomic>
#include <cwchar>
#include <cwctype>
#include <string>

namespace apart {
static std::atomic<bool> on{false};
static int changed; // functions of the table

// The same path in the other folder, or nothing if it is not a saved game.
static bool other(const wchar_t *path, std::wstring &out) {
    if (!path) return false;
    std::wstring flat = path;
    for (wchar_t &c : flat) if (c == L'/') c = L'\\';
    std::wstring low = flat;
    for (wchar_t &c : low) c = wchar_t(towlower(c));
    static const std::wstring FROM = L"\\kingdom hearts iii\\steam\\", SAVES = L"\\savegames";
    size_t at = low.find(FROM);
    if (at == std::wstring::npos) return false;
    size_t account = at + FROM.size(), end = low.find(L'\\', account);
    if (end == std::wstring::npos || low.compare(end, SAVES.size(), SAVES) != 0) return false;
    size_t after = end + SAVES.size();
    if (after < low.size() && low[after] != L'\\') return false;
    out = flat.substr(0, at) + L"\\KINGDOM HEARTS III\\GummiMulti\\together\\" + flat.substr(account);
    return true;
}
struct Path { // the one to give to Windows
    std::wstring changed; const wchar_t *use;
    Path(const wchar_t *path) : use(path) { if (on && other(path, changed)) use = changed.c_str(); }
};

#define APART(result, name, params, args) \
    static result (WINAPI *real_##name) params; \
    static result WINAPI name##_ params { Path at(path); return real_##name args; }
APART(HANDLE, CreateFileW, (LPCWSTR path, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f), (at.use, a, b, c, d, e, f))
static BOOL (WINAPI *real_CreateDirectoryW)(LPCWSTR, LPSECURITY_ATTRIBUTES);
// Whoever has never played has no folder there yet, and Windows only makes the last one.
static BOOL WINAPI CreateDirectoryW_(LPCWSTR path, LPSECURITY_ATTRIBUTES a) {
    Path at(path);
    if (at.use != path)
        for (size_t end = at.changed.find(L"\\GummiMulti\\") + 11; (end = at.changed.find(L'\\', end)) != std::wstring::npos; end++)
            real_CreateDirectoryW(at.changed.substr(0, end).c_str(), nullptr);
    return real_CreateDirectoryW(at.use, a);
}
APART(BOOL, DeleteFileW, (LPCWSTR path), (at.use))
APART(HANDLE, FindFirstFileW, (LPCWSTR path, LPWIN32_FIND_DATAW a), (at.use, a))
APART(DWORD, GetFileAttributesW, (LPCWSTR path), (at.use))
APART(BOOL, GetFileAttributesExW, (LPCWSTR path, GET_FILEEX_INFO_LEVELS a, LPVOID b), (at.use, a, b))
APART(BOOL, SetFileAttributesW, (LPCWSTR path, DWORD a), (at.use, a))
APART(BOOL, RemoveDirectoryW, (LPCWSTR path), (at.use))
#undef APART
static BOOL (WINAPI *real_MoveFileW)(LPCWSTR, LPCWSTR);
static BOOL WINAPI MoveFileW_(LPCWSTR from, LPCWSTR to) { Path a(from), b(to); return real_MoveFileW(a.use, b.use); }

struct Change { const char *name; void *ours, **real; };
static const Change CHANGES[] = {
#define ONE(name) {#name, reinterpret_cast<void *>(name##_), reinterpret_cast<void **>(&real_##name)}
    ONE(CreateFileW), ONE(CreateDirectoryW), ONE(DeleteFileW), ONE(FindFirstFileW), ONE(GetFileAttributesW),
    ONE(GetFileAttributesExW), ONE(SetFileAttributesW), ONE(RemoveDirectoryW), ONE(MoveFileW),
#undef ONE
};

// Once, and for good: this library stays loaded.
[[maybe_unused]] static bool ready() {
    static bool tried = false;
    const int all = int(sizeof CHANGES / sizeof *CHANGES);
    if (tried) return changed == all;
    tried = true;
    HMODULE self;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&ready), &self);
    auto base = reinterpret_cast<BYTE *>(GetModuleHandleW(nullptr));
    auto header = reinterpret_cast<IMAGE_NT_HEADERS *>(base + reinterpret_cast<IMAGE_DOS_HEADER *>(base)->e_lfanew);
    auto table = header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!table.VirtualAddress) return false;
    // All of them or none.
    void **found[sizeof CHANGES / sizeof *CHANGES] = {};
    int count = 0;
    for (auto lib = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + table.VirtualAddress); lib->Name; lib++) {
        if (_stricmp(reinterpret_cast<char *>(base + lib->Name), "kernel32.dll") || !lib->OriginalFirstThunk) continue;
        auto names = reinterpret_cast<IMAGE_THUNK_DATA *>(base + lib->OriginalFirstThunk), places = reinterpret_cast<IMAGE_THUNK_DATA *>(base + lib->FirstThunk);
        for (; names->u1.AddressOfData; names++, places++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto name = reinterpret_cast<char *>(reinterpret_cast<IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData)->Name);
            for (int i = 0; i < all; i++) if (!found[i] && !strcmp(name, CHANGES[i].name)) found[i] = reinterpret_cast<void **>(&places->u1.Function), count++;
        }
    }
    if (count != all) return false;
    for (int i = 0; i < all; i++) *CHANGES[i].real = *found[i];
    for (int i = 0; i < all; i++) {
        DWORD before;
        if (!VirtualProtect(found[i], sizeof(void *), PAGE_READWRITE, &before)) return false;
        InterlockedExchangePointer(found[i], CHANGES[i].ours);
        VirtualProtect(found[i], sizeof(void *), before, &before);
        changed++;
    }
    return true;
}
}

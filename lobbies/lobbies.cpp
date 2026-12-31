// EchoLobbies: the Kronos lobby and the official Christmas lobby in one install.
// The manifest holds the stock lobby under its own names (Christmas builds on it) and our versions under names of their
// own; EchoLobbies.txt lists them (written by oldlook/oldlook.py). When the game looks an asset up, this answers with ours:
//   always  assets evr-runtime's EchoCombat pack would put back to stock
//   kronos  lobby parts, unless the map loader has the Christmas lobby on for this load
//   summer  the 2019 summer lobby, with Summer=1 in EchoLobbies.ini, instead of Kronos. With CDN maps on in the launcher the
//           CDN's lobby (Christmas) is shown and all summer files stay out
//   both    lobby parts of Christmas and Kronos together, when it is on and is the version they were made from (map lines)
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <share.h>
#include <string>
#include <utility>
#include "../include/MinHook.h"

namespace {
std::wstring dir, bin;
constexpr uintptr_t kLookup = 0xfa1fe0;
constexpr uint64_t kLobby = 0xd09afd15b1c75c04;
constexpr size_t kOut = 0x470;  // the lookup's result; +0x418 frame, +0x438 offset in it
using Key = std::pair<uint64_t, uint64_t>;
struct Ours { uint64_t always = 0, kronos = 0, both = 0, summer = 0; };
std::map<Key, Ours> table;
bool haveBoth = false, haveSummer = false, summer = false;
std::map<uint64_t, uint64_t> probes;  // type -> second name of the stock lobby's own row
std::atomic<int> christmas{-1}, served{0}, missed{0};
bool bothFits = true;  // the installed Christmas maps are the ones the combined lobby was made from

void logf(const char* fmt, ...) {
    // not next to the DLL: the launcher overwrites that folder when Echo closes
    FILE* f = _wfsopen((bin + L"\\plugin_logs\\EchoLobbies.log").c_str(), L"a", _SH_DENYNO);
    if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}

using Lookup = uint32_t (*)(void*, uint64_t type, uint64_t name, void*, void*, void*, void*, uint8_t* out);
Lookup orig;  // the map loader's hook, then the game

// The map loader answers for the lobby's own names while the Christmas lobby is on: then the lobby's row is no longer
// at the same place as its second name, which the loader does not know.
void look(void* m, void* s, void* a, void* b, void* c) {
    int now = 0;
    for (auto& [type, twin] : probes) {
        alignas(16) uint8_t x[kOut], y[kOut];
        if (orig(m, type, kLobby, s, a, b, c, x) || orig(m, type, twin, s, a, b, c, y)) continue;
        if (memcmp(x + 0x418, y + 0x418, 8) || memcmp(x + 0x438, y + 0x438, 8)) now = 1;
    }
    if (christmas.exchange(now) != now) logf("lobby: %s", !now ? (summer ? "no CDN map" : "Kronos") : haveBoth && bothFits ? "Christmas and Kronos together" : "Christmas");
}

uint32_t hook(void* m, uint64_t type, uint64_t name, void* s, void* a, void* b, void* c, uint8_t* out) {
    auto it = table.find({type, name});
    if (it == table.end()) return orig(m, type, name, s, a, b, c, out);
    uint64_t mine = it->second.always;
    if (!mine && summer) {
        if (name == kLobby || christmas < 0) look(m, s, a, b, c);  // the lobby's two wings follow the lobby
        if (christmas != 1) {                                      // a CDN lobby map goes first: a mix of the two crashes
            mine = it->second.summer;                              // the wings are the stock (or EchoCombat's) ones
            if (!mine) return orig(m, type, name, s, a, b, c, out);
            if (name == kLobby && type == 0x2a41cf1c1d9e5d32) logf("lobby: summer 2019");
        }
    }
    if (!mine) {
        if (!summer && (name == kLobby || christmas < 0)) look(m, s, a, b, c);
        mine = christmas != 1 ? it->second.kronos : bothFits ? it->second.both : 0;
        if (!mine) return orig(m, type, name, s, a, b, c, out);
    }
    if (orig(m, type, mine, s, a, b, c, out) == 0) { ++served; return 0; }
    if (++missed <= 5) logf("%016llx %016llx: our copy is not in the manifest", type, name);
    return orig(m, type, name, s, a, b, c, out);
}

bool readTable() {
    FILE* f = _wfsopen((dir + L"\\EchoLobbies.txt").c_str(), L"r", _SH_DENYNO);
    if (!f) return false;
    char line[200], when[16];
    unsigned long long t, n, o;
    while (fgets(line, sizeof line, f))
        if (sscanf_s(line, "%llx %llx %llx %15s", &t, &n, &o, when, (unsigned)sizeof when) == 4) {
            if (!strcmp(when, "probe")) probes[t] = o;
            else if (!strcmp(when, "kronos")) table[{t, n}].kronos = o;
            else if (!strcmp(when, "summer")) { table[{t, n}].summer = o; haveSummer = true; }
            else if (!strcmp(when, "both")) { table[{t, n}].both = o; haveBoth = true; }
            else table[{t, n}].always = o;
        } else if (sscanf_s(line, "map %15[a-z0-9_] %llu", when, (unsigned)sizeof when, &t) == 2) {
            WIN32_FILE_ATTRIBUTE_DATA a{};
            std::wstring f = bin + L"\\plugins\\echomaps\\maps\\" + (strcmp(when, "arena") ? L"mpl_lobby_b2" : L"mpl_lobby_b_arena") + L".kfclvl";
            if (GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a) && ((unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow) != t) bothFits = false;
        }
    fclose(f);
    summer = haveSummer && GetPrivateProfileIntW(L"EchoLobbies", L"Summer", 0, (dir + L"\\EchoLobbies.ini").c_str()) != 0;
    return !table.empty();
}

// Christmas=0: the runtime's own "not this lobby map" note, which its log says to delete to undo. Ours only.
void setChristmas() {
    std::wstring note = bin + L"\\plugins\\echomaps\\gpu-guard.json";
    bool on = GetPrivateProfileIntW(L"EchoLobbies", L"Christmas", 1, (dir + L"\\EchoLobbies.ini").c_str()) != 0;
    char have[1024] = {};
    if (FILE* f = _wfsopen(note.c_str(), L"rb", _SH_DENYNO)) { fread(have, 1, sizeof have - 1, f); fclose(f); }
    if (have[0] && !strstr(have, "EchoLobbies")) { logf("Christmas is off: the runtime turned it off for this graphics card"); return; }
    if (on) { if (have[0]) DeleteFileW(note.c_str()); return; }
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW((bin + L"\\plugins\\echomaps\\maps\\mpl_lobby_b2.kfclvl").c_str(), GetFileExInfoStandard, &a)) return;
    if (FILE* f = _wfsopen(note.c_str(), L"wb", _SH_DENYNO)) {
        fprintf(f, "{\"christmas_off_for\": \"%llu %llu fix 5\", \"reason\": \"EchoLobbies.ini\"}\n",
                (unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow,
                (unsigned long long)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime);
        fclose(f);
        logf("Christmas is off in EchoLobbies.ini");
    }
}
}  // namespace

// The game crashed (31 Dec, echovr+0x207db5) when a player left whose sound bank had never loaded: it looked inside
// the missing bank while putting it away. Such an entry is now left alone. Returns false on any other game code.
extern "C" __declspec(dllexport) bool GuardEmptyBank(uintptr_t base) {
    uint8_t* at = reinterpret_cast<uint8_t*>(base + 0x207dae);
    static const uint8_t want[14] = {0x49,0x8b,0x46,0x10, 0x48,0x8b,0xe9, 0xf6,0x80,0x90,0,0,0,1};   // rax = bank; rbp = rcx; test [rax+90h],1
    if (memcmp(at, want, sizeof want)) return false;
    auto* p = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!p) return false;
    uint8_t code[] = {0x49,0x8b,0x46,0x10, 0x48,0x8b,0xe9, 0x48,0x85,0xc0, 0x74,0x15, 0xf6,0x80,0x90,0,0,0,1,
                      0xff,0x25,0,0,0,0, 0,0,0,0,0,0,0,0,      // -> +0x207dbc, on as before
                      0xff,0x25,0,0,0,0, 0,0,0,0,0,0,0,0};     // no bank -> +0x207d77, the next one in the list
    uintptr_t on = base + 0x207dbc, next = base + 0x207d77, stub = reinterpret_cast<uintptr_t>(p);
    memcpy(code + 25, &on, 8); memcpy(code + 39, &next, 8); memcpy(p, code, sizeof code);
    uint8_t jump[14] = {0xff,0x25,0,0,0,0}; memcpy(jump + 6, &stub, 8);
    DWORD old;
    if (!VirtualProtect(at, sizeof jump, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, jump, sizeof jump); VirtualProtect(at, sizeof jump, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof jump);
    return true;
}

// The game crashed (28 and 31 Dec, "Stack allocator ran out of memory") in the first second of the summer lobby: the
// physics step keeps its contacts in a fixed 8 MB block and needed 8.6 and 9.0 MB. The block's size is one constant that
// only the block's set-up reads (exe+0x6a4035, +0x6a405f); it must be changed before the game makes its physics world.
extern "C" __declspec(dllexport) bool GrowPhysicsStack(uintptr_t base) {
    auto* size = reinterpret_cast<uint64_t*>(base + 0x16ca160);
    if (*size != 0x800000 || memcmp(reinterpret_cast<void*>(base + 0x6a4035), "\x48\x8b\x15\x24\x61\x02\x01", 7) ||
        memcmp(reinterpret_cast<void*>(base + 0x6a405f), "\x48\x8b\x15\xfa\x60\x02\x01", 7)) return false;
    DWORD old;
    if (!VirtualProtect(size, 8, PAGE_READWRITE, &old)) return false;
    *size = 0x4000000;      // 64 MB, about 4 million contacts
    VirtualProtect(size, 8, old, &old);
    return true;
}

// Also called by test.py with the address of its private copy of the game.
extern "C" __declspec(dllexport) int Install(uintptr_t base, void* target) {
    if (!readTable()) { logf("no EchoLobbies.txt; no hook"); return 0; }
    if (!target) {
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        if (nt->FileHeader.TimeDateStamp != 0x6452dff6) { logf("not echovr.exe build 631547; no hook"); return 0; }
        target = reinterpret_cast<void*>(base + kLookup);
        // stock start, or the map loader's jump in its place (it must hook first: it refuses changed code)
        if (*static_cast<uint8_t*>(target) != 0xe9 && memcmp(target, "\x48\x89\x5c\x24\x08\x4c\x89\x44\x24\x18\x48\x89\x54\x24\x10\x56\x57\x41\x56", 19)) {
            logf("unexpected game code; no hook"); return 0;
        }
        setChristmas();
        logf("empty sound bank guard %s", GuardEmptyBank(base) ? "on" : "not possible");
        logf("bigger physics block %s", GrowPhysicsStack(base) ? "on" : "not possible");
    }
    bool loader = *static_cast<uint8_t*>(target) == 0xe9;
    MH_STATUS i = MH_Initialize();
    bool ok = (i == MH_OK || i == MH_ERROR_ALREADY_INITIALIZED) && MH_CreateHook(target, reinterpret_cast<void*>(&hook), reinterpret_cast<void**>(&orig)) == MH_OK && MH_EnableHook(target) == MH_OK;
    logf("EchoLobbies 0.3.5: hook %s, %zu assets, map loader %s%s", ok ? "on" : "FAILED", table.size(), loader ? "found" : "not there",
         haveBoth && !bothFits ? "; the Christmas lobby was updated: shown without Kronos until the combined lobby is rebuilt" : "");
    return ok;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        dir = path; dir.resize(dir.find_last_of(L"\\/"));
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        bin = path; bin.resize(bin.find_last_of(L"\\/"));
        if (GetModuleHandleW(L"echovr.exe"))
            if (HANDLE t = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { Install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)), nullptr); return 0; }, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}

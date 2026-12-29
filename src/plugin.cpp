// Economy: a company with money, shops, banks, machines and work. This is the plugin's way in; game addresses belong in src/game
#include "api.h"
#include "browser.h"
#include "fleet.h"
#include "game/game.h"
#include "help.h"
#include "host.h"
#include "hq.h"
#include "mods.h"
#include "screen.h"
#include "start.h"
#include <cstring>

using host::MOD;
static const MLApi* ml;
static uintptr_t open_site = 0; static unsigned ticks = 0; static bool hosted = false, shared = false;      // shared: others are in the game

// ---- when it cannot run, the player is told so on the screen
static const char *trouble = nullptr, *hint = nullptr;
static void Off(uintptr_t site) {
    static uintptr_t was = 0; static unsigned n = 0; if (!site) return; if (site != was) { was = site; n = 0; } n++;
    if (n == 120) ml->Toast(trouble); if (n < 120 || n > 120 + 60 * 20) return;
    MLCard c{}; c.title = "Economy is off"; c.state = trouble; c.hint = hint; ml->Card(&c);
}

static bool Shared() { int player = 0; return ml->Session(&player) != 0; }
static void Frame(uintptr_t site) { if (site && hosted && !Shared()) screen::Frame(site); }
static void Draw(uintptr_t site) { if (hosted && !shared && site == open_site) hq::Draw(site); }
static void Tick(uintptr_t site) {
    static bool met = false; if (!met) {
        met = true; host::Meet();
        if (GetModuleHandleA("infra_core.dll")) { trouble = "Economy and Infrastructure Core cannot run together"; hint = "Take one of the two out of the mods folder"; ml->Log(MOD, "off: Infrastructure Core is installed too, and both would keep the money"); }
    }
    if (trouble) { Off(site); return; } if (!site) return;
    if (site != open_site) { open_site = site; ticks = 0; hosted = false; }
    shared = Shared(); if (shared) { static bool said = false; game::TillBack(site); if (!said) { said = true; ml->Toast("Economy does nothing in multiplayer"); ml->Log(MOD, "it does nothing in multiplayer"); } return; }
    if (!hosted && ++ticks == 60) { hosted = true; host::Site(site); fleet::Site(); hq::Site(); screen::Site(); }      // by now a new map has its names
    if (!hosted) return;
    host::Tick(site); screen::Tick(); help::Tick(); double me[3];
    if (ml->PlayerPos(site, me) && !host::Map().empty()) { fleet::Tick(site, me); hq::Tick(site, me); }
}

static std::string Folder(HINSTANCE h) {
    wchar_t at[MAX_PATH] = L""; GetModuleFileNameW(h, at, MAX_PATH); if (wchar_t* cut = wcsrchr(at, L'\\')) cut[1] = 0;
    char u[MAX_PATH * 3] = ""; WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr); for (char* c = u; *c; c++) if (*c == '\\') *c = '/'; return u;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h); ml = MLBind(); if (!ml) return TRUE;
    if (ml->version < 5) { ml->Log(MOD, "off: it needs Dirt Town Mod Loader 4.0 or newer"); return TRUE; }
    const std::string folder = Folder(h);
    if (game::Init(ml, MOD, Draw)) {
        mods::Init(folder); api::Init(ml, MOD); host::Init(ml); fleet::Init(ml, MOD); hq::Init(ml, MOD, folder.c_str()); browser::Init(ml, MOD); screen::Init(ml, MOD); start::Init(ml, MOD);
        ml->Subscribe(MOD, ML_FRAME, (void*)&Frame);
    } else { trouble = "The game was updated and Economy does not know this version yet"; hint = "Your company is kept as it is. Look for a newer Economy"; }
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) ml->Log(MOD, "off: the loader does not call it"); else if (!trouble) ml->Log(MOD, "ready");
    return TRUE;
}

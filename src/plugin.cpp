// Economy: a company with money, shops, banks, machines and work. This is the plugin's way in; game addresses belong in src/game
#include "api.h"
#include "border.h"
#include "browser.h"
#include "contracts.h"
#include "estate.h"
#include "fleet.h"
#include "game/game.h"
#include "help.h"
#include "host.h"
#include "hq.h"
#include "loose.h"
#include "mods.h"
#include "screen.h"
#include "sell.h"
#include "start.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <string>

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

// How long one round of ours takes, in the log for every 600 of them when the setting for it is on
static bool timed = false;
struct Clock {
    const char* of; double sum = 0, most = 0; int n = 0; LARGE_INTEGER from{}, lap{};
    std::map<std::string, double> parts{};                         // the longest each took in one round
    static double Since(LARGE_INTEGER then) { LARGE_INTEGER to, per; QueryPerformanceCounter(&to); QueryPerformanceFrequency(&per); return 1000. * (double)(to.QuadPart - then.QuadPart) / (double)per.QuadPart; }
    void Start() { QueryPerformanceCounter(&from); lap = from; }
    void Lap(const char* part) { if (timed) { double& longest = parts[part]; longest = std::max(longest, Since(lap)); QueryPerformanceCounter(&lap); } }
    void Stop() {
        if (!timed) return; const double ms = Since(from); sum += ms; most = std::max(most, ms); if (++n < 600) return;
        std::string slow; char s[64]; for (const auto& [part, longest] : parts) if (longest > .3) { snprintf(s, sizeof s, ", %s %.1f", part.c_str(), longest); slow += s; }
        ml->Log(MOD, "%s: %.3f ms on average, %.3f at most%s", of, sum / n, most, slow.c_str()); sum = most = 0; n = 0; parts.clear();
    }
};
static Clock tick_clock{ "tick" }, draw_clock{ "draw" }, window_clock{ "window" };

static bool Shared() { int player = 0; return ml->Session(&player) != 0; }
static void Frame(uintptr_t site) { if (!site || !hosted || Shared()) return; window_clock.Start(); screen::Frame(site); window_clock.Stop(); }
static void Draw(uintptr_t site) { if (!hosted || shared || site != open_site) return; draw_clock.Start(); hq::Draw(site); loose::Draw(site); draw_clock.Stop(); }
static void Tick(uintptr_t site) {
    static bool met = false; if (!met) {
        met = true; host::Meet();
        if (GetModuleHandleA("infra_core.dll")) { trouble = "Economy and Infrastructure Core cannot run together"; hint = "Take one of the two out of the mods folder"; ml->Log(MOD, "off: Infrastructure Core is installed too, and both would keep the money"); }
    }
    if (trouble) { Off(site); return; } if (!site) return;
    if (site != open_site) { open_site = site; ticks = 0; hosted = false; }
    shared = Shared(); if (shared) { static bool said = false; game::TillBack(site); if (!said) { said = true; ml->Toast("Economy does nothing in multiplayer"); ml->Log(MOD, "it does nothing in multiplayer"); } return; }
    if ((!hosted && ++ticks == 60) || (hosted && host::Waiting(site))) { hosted = true; host::Site(site); fleet::Site(); hq::Site(); loose::Site(); screen::Site(); border::Site(site); sell::Site(); estate::Site(site); contracts::Site(); }      // by now a new map has its names
    if (!hosted) return;
    static unsigned n = 0; if (char s[16]; n++ % 60 == 0) timed = ml->Setting(MOD, "write how long it takes into the log", s, sizeof s) && s[0] == 'y';
    tick_clock.Start(); host::Tick(site); contracts::Tick(site); tick_clock.Lap("host"); screen::Tick(); if (const HandToolsApi* hand = host::HandTools(); hand && hand->version >= 2 && screen::IsOpen()) hand->Rest(); tick_clock.Lap("screen"); help::Tick(); tick_clock.Lap("help"); double me[3];
    if (ml->PlayerPos(site, me) && !host::Map().empty()) { fleet::Tick(site, me); tick_clock.Lap("fleet"); estate::Tick(site); tick_clock.Lap("land"); border::Keys(site); if (loose::Placing()) loose::Tick(site, me); else hq::Tick(site, me); tick_clock.Lap("hq"); loose::Run(site, me); tick_clock.Lap("loose"); border::Tick(site, me); tick_clock.Lap("edge"); sell::Tick(site); tick_clock.Lap("loads"); }
    tick_clock.Stop();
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
        mods::Init(folder); api::Init(ml, MOD); host::Init(ml); fleet::Init(ml, MOD); hq::Init(ml, MOD, folder.c_str()); loose::Init(ml, MOD, folder.c_str()); browser::Init(ml, MOD); border::Init(ml, MOD); sell::Init(ml, MOD); contracts::Init(ml, MOD); screen::Init(ml, MOD); start::Init(ml, MOD);
        ml->Subscribe(MOD, ML_FRAME, (void*)&Frame);
    } else { trouble = "The game was updated and Economy does not know this version yet"; hint = "Your company is kept as it is. Look for a newer Economy"; }
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) ml->Log(MOD, "off: the loader does not call it"); else if (!trouble) ml->Log(MOD, "ready");
    return TRUE;
}

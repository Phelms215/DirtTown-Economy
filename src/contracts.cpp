#include "contracts.h"
#include "company/standing.h"
#include "host.h"
#include <algorithm>

namespace contracts {
using namespace economy;
static const MLApi* ml; static const char* MOD;
struct Ear { std::string mod; void (*heard)(uintptr_t, const EconomyContract*, int); }; static std::vector<Ear> ears;
static Standing& standing = *new Standing; static std::string of; static unsigned ticks = 0;
template <class F> static bool Safely(const char* who, F f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(MOD, "%s failed when it was called", who); return false; } }

void Init(const MLApi* a, const char* m) { ml = a; MOD = m; }
static int State(Stage s) { switch (s) { case Stage::offered: return ECONOMY_OFFERED; case Stage::tender: return ECONOMY_TENDER; case Stage::active: return ECONOMY_SIGNED; case Stage::done: return ECONOMY_DONE; case Stage::failed: return ECONOMY_GIVEN_UP; case Stage::lost: return ECONOMY_LOST; } return ECONOMY_NO_CONTRACT; }
static EconomyContract Say(const Contract& c) { EconomyContract o{}; o.id = c.id.c_str(); o.name = c.name.c_str(); o.client = c.client.c_str(); o.map = c.map.c_str(); o.state = State(c.stage); o.percent = Percent(c); o.worked = c.worked; o.hours = c.hours; return o; }
static bool Open() { return host::Company().Founded() && host::Usable(nullptr); }
int Of(const char* id, EconomyContract* out) {
    static Contract last; if (out) *out = {}; if (!id || !Open()) return ECONOMY_NO_CONTRACT;      // last: so that the texts stay good after the contract is off the list
    for (const Contract& c : host::Company().Contracts()) if (c.id == id) { if (out) { last = c; *out = Say(last); } return State(c.stage); } return ECONOMY_NO_CONTRACT;
}
int On(const char* mod, void (*heard)(uintptr_t, const EconomyContract*, int)) { if (!mod || !*mod) return 0; std::erase_if(ears, [&](const Ear& e) { return e.mod == mod; }); if (heard) ears.push_back({ mod, heard }); return 1; }
void Site() { standing.Start(host::Company().Contracts()); of = host::Slug(); ticks = 0; }
void Tick(uintptr_t site) {
    if (!Open()) return; if (of != host::Slug()) { Site(); return; } if (++ticks % 15) return;
    for (const Change& c : standing.Step(host::Company().Contracts())) {
        EconomyContract now = Say(c.now); if (c.gone) now.state = ECONOMY_NO_CONTRACT; const int before = c.fresh ? ECONOMY_NO_CONTRACT : State(c.before);
        for (const Ear& e : std::vector<Ear>(ears)) Safely(e.mod.c_str(), [&] { e.heard(site, &now, before); });      // one may stop listening, or change the company, while it is told
    }
}
}

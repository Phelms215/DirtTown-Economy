// An example of what the Economy SDK does: a material with a price, something a job counts, and a page in the company's browser
#include "../../third_party/modloader/modloader.h"
#include "economy.h"
#include <cstdio>
#include <string>

static const char* const MOD = "economy_example";
static const MLApi* ml;
static const EconomyApi* eco;
static int stakes = 0;
static std::string map;

static void Page(uintptr_t, const EconomyPage* p) {
    char t[64];
    p->Head("Survey stakes");
    p->Text("Wooden stakes with a red top, to mark out a plot.");
    snprintf(t, sizeof t, "$%.2f", eco->Price("example_stake"));
    p->Row("One stake", t);
    snprintf(t, sizeof t, "%d", stakes);
    p->Row("Set on this map", p->start ? "-" : t);
    if (p->Button("Jobs out for bids", 1)) p->Go("bidboard.dirt");
}
static void Meet() {
    eco = EconomyBind();
    if (!eco) { ml->Log(MOD, "Economy is not here"); return; }
    EconomyItem stake{};
    stake.id = "example_stake"; stake.title = "Survey stake"; stake.sort = "materials"; stake.price = 4;
    eco->Item(&stake);
    eco->Counts("example_stakes");
    EconomySite s{};
    s.address = "stakes.dirt"; s.title = "Stakes"; s.slogan = "The page of the example mod"; s.head = "#8a1f1f"; s.draw = Page;
    eco->Site(&s);
    if (eco->version >= 4) {                                      // stakes in bundles, sold at the edge of the map: pieces of this size on a truck are counted
        EconomyGood g{};
        g.id = "example:bundle"; g.name = "survey stakes"; g.one = "bundle"; g.price = 30; g.half[0] = .11f; g.half[1] = .09f; g.half[2] = .61f;
        eco->Good(&g);
    }
}
static void Tick(uintptr_t site) {
    static bool met = false;
    if (!met) { met = true; Meet(); }
    if (!eco) return;
    if (map != eco->Map()) { map = eco->Map(); stakes = 0; if (!map.empty()) eco->Measure("example_stakes", 0); }
    if (!ml->KeyPressed(MOD, "set a stake") || eco->IsOpen() || !eco->Founded()) return;
    if (!eco->Charge("example_stake", 1, nullptr)) { ml->Toast("The company cannot pay for a stake"); return; }
    eco->Measure("example_stakes", ++stakes);
    if (eco->version >= 5) eco->Worth(site, MOD, stakes * eco->Price("example_stake"), "example_stakes");      // it raises what the land brings, when it is the company's
    ml->Toast("One stake set");
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    ml = MLBind();
    if (ml) ml->Subscribe(MOD, ML_TICK, (void*)&Tick);
    return TRUE;
}

#include "api.h"
#include "browser.h"
#include "catalog.h"
#include "contracts.h"
#include "estate.h"
#include "fleet.h"
#include "game/game.h"
#include "host.h"
#include "loose.h"
#include "screen.h"
#include "sell.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

namespace api {
using namespace economy;
static const MLApi* ml; static const char* MOD;
static void Copy(char* to, int n, const std::string& s) { if (n > 0) { const size_t k = std::min((size_t)n - 1, s.size()); memcpy(to, s.data(), k); to[k] = 0; } }
static std::string T(const char* s) { return s ? s : ""; }
template <class F> static bool Safely(const std::string& who, F f) {      // a mod that fails is named in the log
    const char* const name = who.c_str(); __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(MOD, "%s failed when it was called", name); return false; }
}

// ---- the company
static int Pay(const char* id, double dollars, const char* why) {
    Company& c = host::Company(); if (!id || !*id || !c.Founded() || host::Map().empty() || !std::isfinite(dollars) || c.Did(id)) return 0;
    const Cents n = std::llround(std::fabs(dollars) * 100); if (dollars >= 0) c.Take(id, n, T(why), host::Map()); else if (!c.Spend(id, n, T(why), host::Map())) return 0;
    host::Changed(); return 1;
}
static int Charge(const char* item, double amount, const char* why) {
    Company& c = host::Company(); const double p = item ? host::Price(item) : -1; if (!c.Founded() || host::Map().empty() || p < 0 || !(amount >= 0) || !std::isfinite(amount)) return 0;
    if (!c.Charge(why && *why ? why : catalog::Title(item), std::llround(p * amount * 100), host::Map())) return 0;
    host::Changed(); return 1;
}
static int Item(const EconomyItem* i) {
    if (!i || !i->id || !*i->id) return 0; const std::string sort = T(i->sort);
    if (i->price >= 0 && sort != "machines" && sort != "goods" && sort != "materials" && sort != "mix") { ml->Log(MOD, "%s was not taken: its sort is \"%s\", and has to be machines, goods, materials or mix", i->id, sort.c_str()); return 0; }
    catalog::Tell({ i->id, T(i->title), T(i->about), T(i->needs), sort, std::isfinite(i->price) ? i->price : -1 }); return 1;
}
static void Title(const char* item, char* out, int n) { std::string t = T(item); if (const catalog::Item* i = catalog::Of(t); i && !catalog::Find(t)) t = i->title; else t = catalog::Title(t); Copy(out, n, t); }

// ---- the site of a contract
struct Layer { std::string type; int (*lay)(uintptr_t, const char*, const EconomyPiece*, int, char*, int); };
static std::vector<Layer> layers;
static int Lays(const char* type, int (*lay)(uintptr_t, const char*, const EconomyPiece*, int, char*, int)) { if (!type || !*type || !lay) return 0; std::erase_if(layers, [&](const Layer& l) { return l.type == type; }); layers.push_back({ type, lay }); return 1; }
static std::set<std::pair<std::string, std::string>> laid;         // contract, type: this mod has put up its part already, and another one had to wait
void Laid() { laid.clear(); }
bool Lay(uintptr_t site, const Contract& c, const Data& file, std::string* why) {
    struct Words { std::string type; std::vector<std::string> notes; std::vector<const char*> at; }; std::vector<std::unique_ptr<Words>> words; std::map<const Layer*, std::vector<EconomyPiece>> to;
    for (const Table* t : file.All("piece")) {
        auto w = std::make_unique<Words>(); w->type = t->Text("type"); EconomyPiece p{}; const auto at = t->Numbers("at"), ends = t->Numbers("ends"); p.id = (int)t->Number("id"); p.yaw = (float)(t->Number("turned") * .0174532925); p.damaged = t->Text("state") == "damaged";
        const Layer* own = nullptr; for (const Layer& l : layers) if (w->type.rfind(l.type, 0) == 0 && (!own || l.type.size() > own->type.size())) own = &l; if (!own) { *why = "no mod here puts up " + w->type; return false; }
        if (at.size() == 2) { p.at[0] = at[0]; p.at[2] = at[1]; p.at[1] = game::Ground(site, (float)at[0], (float)at[1]); if (!std::isfinite(p.at[1])) { *why = w->type + " would stand off the map"; return false; } } else if (at.size() == 3) for (size_t k = 0; k < 3; k++) p.at[k] = at[k];
        for (size_t k = 0; k < 2 && k < ends.size(); k++) p.ends[k] = (int)ends[k];
        for (const auto& [k, v] : t->keys) if (k != "id" && k != "type" && k != "at" && k != "turned" && k != "state" && k != "ends") { w->notes.push_back(k); w->notes.push_back(t->Text(k)); if (const double* d = std::get_if<double>(&v.v)) { char n[32]; snprintf(n, sizeof n, "%g", *d); w->notes.back() = n; } }
        for (const std::string& s : w->notes) w->at.push_back(s.c_str()); p.type = w->type.c_str(); p.notes = w->at.data(); p.note_count = (int)w->at.size() / 2; to[own].push_back(p); words.push_back(std::move(w));
    }
    for (const auto& [l, pieces] : to) { if (laid.count({ c.id, l->type })) continue; char no[256] = ""; int ok = 0; Safely(l->type, [&, l = l, p = pieces.data(), n = (int)pieces.size()] { ok = l->lay(site, c.id.c_str(), p, n, no, sizeof no); }); no[sizeof no - 1] = 0; if (!ok) { *why = *no ? no : "the mod for " + l->type + " did not do it"; return false; } laid.insert({ c.id, l->type }); }
    return true;
}

// ---- loads
struct Hauler { std::string mod; int (*take)(uintptr_t, const EconomyTruck*, char*, int); void (*put)(uintptr_t, const EconomyTruck*, const char*); };
static std::vector<Hauler> haulers;
static int Hauls(const char* mod, int (*take)(uintptr_t, const EconomyTruck*, char*, int), void (*put)(uintptr_t, const EconomyTruck*, const char*)) { if (!mod || !*mod || !take || !put) return 0; std::erase_if(haulers, [&](const Hauler& h) { return h.mod == mod; }); haulers.push_back({ mod, take, put }); return 1; }
void Take(uintptr_t site, const EconomyTruck& t, Data* out) {
    for (const Hauler& h : haulers) { std::vector<char> text(1 << 16); int n = 0; if (!Safely(h.mod, [&] { n = h.take(site, &t, text.data(), (int)text.size()); }) || n <= 0) continue; text.back() = 0; if (out) out->Add("other").Set("mod", h.mod).Set("text", std::string(text.data(), strnlen(text.data(), std::min((size_t)n, text.size())))); }
}
void Put(uintptr_t site, const EconomyTruck& t, const Data& from) {
    for (const Table* o : from.All("other")) { const std::string mod = o->Text("mod"), text = o->Text("text"); const auto h = std::find_if(haulers.begin(), haulers.end(), [&](const Hauler& x) { return x.mod == mod; }); if (h == haulers.end()) { ml->Toast(("Part of the load is lost: it needs the mod " + mod).c_str()); continue; } Safely(mod, [&] { h->put(site, &t, text.c_str()); }); }
}

// ---- deliveries
struct Carrier { std::string mod; int (*take)(uintptr_t, const EconomyOrder*); }; static std::vector<Carrier> carriers; static uint32_t last_order = 0;
static int Carries(const char* mod, int (*take)(uintptr_t, const EconomyOrder*)) { if (!mod || !*mod) return 0; std::erase_if(carriers, [&](const Carrier& c) { return c.mod == mod; }); if (take) carriers.push_back({ mod, take }); return 1; }
bool Carried() { return !carriers.empty(); }
uint32_t Offer(uintptr_t site, const std::string& item, const std::string& title, int sort, double left, double kg, double x, double z) {
    const EconomyOrder o{ ++last_order, item.c_str(), title.c_str(), sort, left, kg, { x, z } };
    for (const Carrier& c : carriers) { int yes = 0; if (Safely(c.mod, [&] { yes = c.take(site, &o); }) && yes) return o.id; } return 0;
}
static uintptr_t Deliver(uint32_t order, double x, double z, float yaw, int exact, char* why, int n) { std::string no; const uintptr_t m = std::isfinite(x) && std::isfinite(z) && std::isfinite(yaw) ? fleet::Deliver(order, x, z, yaw, exact != 0, &no) : 0; if (why) Copy(why, n, no); return m; }

static int Note(uint32_t tag, const char* key, char* out, int n) { Copy(out, n, ""); const economy::Tag* t = key ? host::Record().Get(tag) : nullptr; if (!t) return 0; const auto i = t->notes.find(key); if (i == t->notes.end()) return 0; Copy(out, n, i->second); return 1; }
static void SetNote(uint32_t tag, const char* key, const char* text) { economy::Tag* t = key && *key ? host::Record().Get(tag) : nullptr; if (!t) return; if (text && *text) t->notes[key] = text; else t->notes.erase(key); }
static const EconomyApi TABLE = { ECONOMY_API,
    []() -> int { return host::Company().Founded() && !host::Map().empty() && host::Usable(nullptr); }, [] { return host::Map().c_str(); }, []() -> int { return host::AtHome(); }, [] { return (double)host::Company().Money() / 100; }, Pay, Charge,
    Item, [](const char* i) { return i ? host::Price(i) : -1.; }, Title,
    [](const char* m) { if (m && *m) host::Counts(m); }, [](const char* m, double have) { if (m && *m && std::isfinite(have)) host::Measure(m, have); }, Lays,
    fleet::Tag, Note, SetNote, fleet::Paid, Hauls,
    browser::Site, []() -> int { return screen::IsOpen(); }, [](const char* a) { screen::Open(T(a)); },
    Carries, Deliver, [](uint32_t o, double m3) { return std::isfinite(m3) ? loose::Tipped(o, m3) : 0; }, [](uint32_t o) { if (!fleet::GiveBack(o)) loose::GiveBack(o); },
    [] { return host::Company().Founded() ? host::Slug().c_str() : ""; },
    [](const char* from, const char* text) -> int { if (!text || !*text) return 0; host::Tell(text, from); return host::Company().Founded() && host::Usable(nullptr); },
    sell::Good, sell::Demand, sell::SetDemand, sell::Price, sell::Want, sell::OnDelivery,
    estate::Worth, contracts::Of, contracts::On,
    [] { return host::Company().Founded() ? host::Company().name.c_str() : ""; }
};
void Init(const MLApi* a, const char* mod) { ml = a; MOD = mod; }
}
extern "C" __declspec(dllexport) const EconomyApi* EconomyGet(int version) { return version >= 1 && version <= ECONOMY_API && api::ml ? &api::TABLE : nullptr; }

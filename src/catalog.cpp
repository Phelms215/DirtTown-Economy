#include "catalog.h"
#include "company/data.h"
#include "company/file.h"
#include "game/game.h"
#include "mods.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <unordered_map>

namespace catalog {
namespace fs = std::filesystem; using namespace economy;
static const MLApi* ml; static const char* MOD; static std::vector<Item> all; static std::unordered_map<std::string, size_t> by; static size_t rows = 0;
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }

// What a mod's item file tells: enough of it to weigh the thing and to see what sort it is.
struct Facts { double kg = 0, track = 0; bool wheels = false, fits = false; };
static Facts Weigh(const std::string& text) {
    Facts f; std::string part; size_t i = 0;
    while (i < text.size()) {
        size_t e = text.find('\n', i); if (e == std::string::npos) e = text.size();
        size_t a = i; while (a < e && (text[a] == ' ' || text[a] == '\t')) a++;
        if (a < e && text[a] == '[') { part.clear(); for (size_t k = a; k < e && text[k] != '#'; k++) if (!strchr("[] \r\t", text[k])) part += text[k]; }
        else if (const size_t eq = text.find('=', a); eq != std::string::npos && eq < e && text[a] != '#') {
            std::string key = text.substr(a, eq - a); while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
            const double v = atof(text.c_str() + eq + 1);
            if (part == "body" && key == "mass") f.kg += v;
            if (part == "track_pair" && key == "radius") f.track = std::max(f.track, v);
            if (part == "hooks" && key == "offset") f.fits = true;
        }
        if (part == "wheels" || part == "axle" || part == "engine" || part == "seat") f.wheels = true;      // some machines have wheels of a sort of their own, as a trench roller: what has an engine or a seat is no thing either
        if (part == "bucket" || part == "bracket" || part == "container") f.fits = true;
        i = e + 1;
    }
    return f;
}
static std::map<std::string, Facts> facts; static std::map<std::string, std::string> from; static bool weighed = false;
static void Weigh(const mods::Mod& mod) {
    const fs::path dir = P(mod.folder); std::string text; if (!ReadFile(S(dir / "mod.toml"), &text)) return;
    // these files are the game's, with more in them than ours: only the lines we need are looked at
    std::string id, file; const std::string name = mod.title.empty() ? mod.name : mod.title;
    auto Take = [&] { std::string t; if (!id.empty() && !file.empty() && !facts.count(id) && ReadFile(S(dir / P(file)), &t)) { facts[id] = Weigh(t); from[id] = name; } id.clear(); file.clear(); };
    bool item = false; size_t i = 0;
    while (i < text.size()) {
        size_t e = text.find('\n', i); if (e == std::string::npos) e = text.size(); const std::string l = text.substr(i, e - i); i = e + 1;
        const size_t a = l.find_first_not_of(" \t\r"); if (a == std::string::npos || l[a] == '#') continue;
        if (l[a] == '[') { Take(); item = l.compare(a, 8, "[[item]]") == 0; continue; }
        const size_t q = l.find('"', a), z = q == std::string::npos ? q : l.find('"', q + 1); if (!item || z == std::string::npos) continue;
        const std::string key = l.substr(a, l.find_first_of(" =\t", a) - a), v = l.substr(q + 1, z - q - 1);
        if (key == "id") id = v; else if (key == "file") file = v;
    }
    Take();
}

static std::map<std::string, double> priced; static std::map<std::string, std::string> named, sorted, abouts, needs, finds; static std::vector<Told> told; static bool stale = false; static std::map<std::string, bool> kept_back;
static void ReadPrices(const std::string& file) {
    std::string text, why; Data d; if (!ReadFile(file, &text)) return;
    if (!Parse(text, &d, &why)) { ml->Log(MOD, "%s: %s", file.c_str(), why.c_str()); return; }
    for (const char* part : { "machines", "goods", "materials", "mix" }) if (const Table* t = d.One(part)) for (const auto& [k, v] : t->keys) { priced[k] = std::max(0.0, t->Number(k)); sorted[k] = part; }
    if (const Table* t = d.One("not_sold")) for (const auto& [k, v] : t->keys) kept_back[k] = t->Flag(k);
    const auto Words = [&](const char* part, std::map<std::string, std::string>* to) { if (const Table* t = d.One(part)) for (const auto& [k, v] : t->keys) (*to)[k] = t->Text(k); };
    Words("names", &named); Words("about", &abouts); Words("needs", &needs); Words("find", &finds);
}
static bool Sold(const std::string& id) { const auto s = sorted.find(id); return s == sorted.end() || (s->second != "materials" && s->second != "mix"); }      // the others their mod charges for itself
static double Round(double v) { const double step = v < 1000 ? 10 : v < 10000 ? 100 : v < 100000 ? 500 : 5000; return std::max(step, std::round(v / step) * step); }
static std::string Clean(const std::string& s) {                  // the mods write bullets and bars; the game's typewriter has few signs
    std::string o; for (size_t i = 0; i < s.size(); i++) { if (s.compare(i, 3, "\xE2\x80\xA2") == 0) { o += '-'; i += 2; } else if (s[i] == '|') o += '-'; else o += s[i]; }
    size_t k; while ((k = o.find("  ")) != std::string::npos) o.erase(k, 1); return o;
}
int made = 0;
static void Build() {
    made++;
    all.clear(); by.clear(); const auto list = game::Catalog(); rows = game::CatalogSize(); stale = false;
    for (const auto& r : list) {
        if (r.type < 0x100 || r.type > 0x103 || by.count(r.name)) continue;
        if (!Sold(r.name)) continue;
        Item it; it.id = r.name; it.title = Clean(named.count(it.id) ? named[it.id] : r.title); if (const auto m = from.find(it.id); m != from.end()) it.mod = m->second;
        it.about = abouts.count(it.id) ? abouts[it.id] : ""; it.needs = needs.count(it.id) ? needs[it.id] : ""; it.find = finds.count(it.id) ? finds[it.id] : "";
        const auto f = facts.find(it.id); const Facts w = f == facts.end() ? Facts{} : f->second; it.kg = w.kg;
        it.sort = r.type == 0x102 ? Sort::trailer : r.type == 0x103 ? Sort::piece : r.type == 0x101 ? (w.fits ? Sort::attachment : Sort::piece) : f == facts.end() || w.wheels || w.track >= .15 ? Sort::vehicle : Sort::piece;
        if (const auto s = sorted.find(it.id); s != sorted.end()) it.sort = s->second == "goods" ? Sort::piece : r.type == 0x102 ? Sort::trailer : r.type == 0x100 ? Sort::vehicle : it.sort == Sort::piece ? Sort::attachment : it.sort;
        double p = 0; if (const auto q = priced.find(it.id); q != priced.end()) p = q->second; else {
            it.guessed = true; const double kg = w.kg > 0 ? w.kg : it.sort == Sort::vehicle ? 12000 : it.sort == Sort::trailer ? 5000 : 800;
            p = Round(kg * (it.sort == Sort::vehicle ? 13 : it.sort == Sort::trailer ? 5 : it.sort == Sort::attachment ? 5.5 : .6));
        }
        if (const auto q = kept_back.find(it.id); q != kept_back.end()) it.sold = !q->second;
        it.price = (Cents)std::llround(p * 100); by[it.id] = all.size(); all.push_back(it);
    }
}
void Init(const MLApi* a, const char* mod) { ml = a; MOD = mod; }
static std::string own;
static void ReadAll() {
    priced.clear(); named.clear(); sorted.clear(); abouts.clear(); needs.clear(); finds.clear(); kept_back.clear();
    for (const Told& t : told) { if (t.dollars >= 0) { priced[t.id] = t.dollars; sorted[t.id] = t.sort.empty() ? "goods" : t.sort; } if (!t.title.empty()) named[t.id] = t.title; if (!t.about.empty()) abouts[t.id] = t.about; if (!t.needs.empty()) needs[t.id] = t.needs; }
    mods::Files("prices.toml", [](const mods::Mod&, const std::string& f) { ReadPrices(f); });
    if (!own.empty()) ReadPrices(own);
}
void Read(const std::string& own_prices) { own = own_prices; ReadAll(); if (!weighed) { weighed = true; for (const mods::Mod& m : mods::All()) Weigh(m); } Build(); }
void Tell(const Told& t) { std::erase_if(told, [&](const Told& o) { return o.id == t.id; }); told.push_back(t); stale = true; }
void Tick() { if (stale && !mods::All().empty()) { ReadAll(); Build(); } else if (game::CatalogSize() != rows) Build(); }
const std::vector<Item>& All() { return all; }
const Item* Find(const std::string& id) { const auto i = by.find(id); return i == by.end() ? nullptr : &all[i->second]; }
double Price(const std::string& id) { if (const auto p = priced.find(id); p != priced.end()) return p->second; const Item* i = Find(id); return i ? (double)i->price / 100 : -1; }
std::string Title(const std::string& id) { const Item* i = Find(id); const auto n = named.find(id); return i ? i->title : n != named.end() ? n->second : id; }
bool Mix(const std::string& id) { const auto s = sorted.find(id); return s != sorted.end() && s->second == "mix"; }
bool AnyMix() { for (const auto& [id, s] : sorted) if (s == "mix") return true; return false; }
const Item* Of(const std::string& m) {                            // "delivered_dozer_2", "large_loader_bucket": the last that is in it, of those the longest
    static std::unordered_map<std::string, std::string> known; static int last = -1; if (last != made) { known.clear(); last = made; }
    if (const auto k = known.find(m); k != known.end()) return Find(k->second);
    std::string best; size_t end = 0, len = 0;
    auto Try = [&](const std::string& id, bool sold) { const size_t at = m.rfind(id); if (at == std::string::npos || id.empty()) return; const size_t e = at + id.size(); if (e > end || (e == end && id.size() > len)) { end = e; len = id.size(); best = sold ? id : ""; } };
    for (const auto& [id, i] : by) Try(id, true); for (const auto& [id, s] : sorted) if (!Sold(id)) Try(id, false);
    known[m] = best; return Find(best);
}
Cents Hire(const Item& i) { return std::max<Cents>(500, i.price / 1000 / 100 * 100); }      // a day of 8 hours is .8 % of its price. Real yards take .4 to .5 % by the day, and more by the hour
Cents Freight(const Item& i) { return i.sort == Sort::piece ? 0 : (15000 + i.price / 1000) / 1000 * 1000; }
}

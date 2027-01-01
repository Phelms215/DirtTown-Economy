#include "host.h"
#include "api.h"
#include "catalog.h"
#include "company/file.h"
#include "company/kept.h"
#include "company/later.h"
#include "company/writer.h"
#include "fleet.h"
#include "mods.h"
#include "game/game.h"
#include <fstream>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <filesystem>

namespace host {
namespace fs = std::filesystem;
static constexpr double WORK_HOUR = 5 * 60 * 60;                  // ticks: five minutes of play are one hour of work
static const MLApi* ml;
static economy::Company company; static economy::Record record;
static std::string map, title, save, home, refused, dir, slug;     // home: the folder our files are in. dir: the company's own in it, "" for none
static bool picked = false; static std::string asked, shut;
static bool dirty = false; static unsigned ticks = 0, dirty_at = 0;
static fs::file_time_type written;
enum { COMPANY, RECORD, KEPT }; static economy::Later& later = *new economy::Later; static economy::Owed& owed = *new economy::Owed;

economy::Company& Company() { return company; }
economy::Record& Record() { return record; }
const std::string& Map() { return map; }
const std::string& MapTitle() { return title; }
const std::string& Home() { return home; }
void Changed() { if (!dirty) dirty_at = ticks; dirty = true; }
void Tell(const std::string& text, const char* from) {
    if (text.empty()) return;
    ml->Toast(text.c_str());
    if (company.Founded() && refused.empty() && company.Tell(text, map, from ? from : "")) Changed();
}
bool Usable(std::string* why) { if (why) *why = refused; return refused.empty(); }

static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static fs::file_time_type Time(const std::string& f) { std::error_code e; const auto t = fs::last_write_time(P(f), e); return e ? fs::file_time_type{} : t; }
static std::string CompanyFile() { return dir + "/company.toml"; }
static std::string RecordDir() { return (dir.empty() ? home : dir) + "/saves"; }
static std::string NewFile() { std::string m = map; std::replace(m.begin(), m.end(), '/', '-'); return RecordDir() + "/new-" + m + ".toml"; }     // of a map not saved yet
static std::string RecordFile() { return save.empty() ? NewFile() : RecordDir() + "/" + S(P(save).stem()) + ".toml"; }

bool AtHome() { return company.Founded() && company.home == map; }
double Price(const std::string& item) {
    double p = catalog::Price(item); if (p < 0) return p;
    if (catalog::Mix(item)) return AtHome() ? p * company.MixPart() : p;
    if (const catalog::Item* i = catalog::Find(item); i && i->sort == catalog::Sort::piece && company.Founded()) p *= company.GoodsPart();
    return p;
}
economy::Cents Cost(const std::string& item) { return std::llround(std::max(0., Price(item)) * 100); }
static bool told_trouble = false;                                 // once, not each time it is tried
static void Unsaved(const std::string& why) { if (told_trouble) return; told_trouble = true; ml->Log(MOD, "company not saved: %s", why.c_str()); ml->Toast("The company could not be saved. It is tried again"); }
bool Write() {                                                    // false: it is not on the disk, and who asked may undo what it did. What is so then is written soon
    std::string why; later.Wait(); if (!refused.empty() || dir.empty() || !company.Founded()) { dirty = false; return false; }
    if (owed.Put(CompanyFile(), company.Save(), &why, false)) { dirty = false; return true; }
    Unsaved(why); dirty = true; dirty_at = ticks; return false;
}
static void WriteSoon() {                                         // the same, but the game does not wait for the disk
    dirty = false; if (!refused.empty() || dir.empty() || !company.Founded()) return;
    later.Add(COMPANY, [f = CompanyFile(), c = company](std::string* why) { return owed.Put(f, c.Save(), why); });
}
// The record belongs to the map's save: it is written when the game writes it, so loading an older save brings the older record.
// The file's first line says which writing of the save it goes with. The game also saves while it closes, when we are not
// asked any more: so what is there now is kept beside it all the time, and is the right one if the save has been written since.
static std::string Stamp() { return "# with the save of " + std::to_string((long long)Time(save).time_since_epoch().count()) + "\n"; }
static std::string NowFile() { return RecordFile() + ".now"; }
static std::string kept, left;                                     // left: the new game's file that went over into this save's
static void Forget(const std::string& f) { std::error_code e; for (const char* n : { "", ".1", ".2", ".3" }) fs::remove(P(f + n), e); }
// What goes with older saves stays as well, see company/kept.h: the record of each, and the game's save itself beside it. A company's file has one copy a day.
// On a thread of its own, as a whole save is read for it, and nobody waits for that but the next map
static economy::Writer& keeper = *new economy::Writer; static std::mutex note_lock; static std::string note;
static struct { std::string save, stamp, text, dir; bool fresh = false; } due;
constexpr uint64_t SAVES_MOST = 1ull << 30;
static const char* const HOW = "These are copies of your saves. Economy makes one each time the game saves: the last ten of each slot,\r\nthen one a day for thirty days, never more than 1 GB. The newest of a slot always stays.\r\n\r\n"
    "To go back to one:\r\n1. Close the game.\r\n2. Open the folder of the slot. The file names say when it was saved: 20261231-153406 is December 31, 2026, 15:34:06.\r\n"
    "3. Copy the one you want into the folder \"saves\", two folders up from here.\r\n4. Give the copy a slot number that is not taken yet: player-mill_hollow.4.save, if 2 and 3 are there.\r\n   Do not write over a save you still want.\r\n5. Start the game and open that slot.\r\n\r\n"
    "Plans, lines, pipes, concrete, buildings and workers of our mods find their own state for that save. Nothing else has to be copied.\r\n"
    "The company's money is the same for all saves, on purpose: it stays as it is now. Its file has a copy for each day\r\nin economy/companies/<company>/days, to put in place of company.toml while the game is closed.\r\n";
static void Older() {
    if (due.save.empty() || home.empty()) { due = {}; return; }
    keeper.Add([home = home, d = std::move(due)] {
        if (d.stamp != "# with the save of " + std::to_string((long long)Time(d.save).time_since_epoch().count()) + "\n") return;
        std::string why, had; const std::string saves = home + "/kept_saves", read = saves + "/READ ME.txt"; bool ok = economy::KeepFor(d.dir, d.save, d.stamp + d.text, d.fresh, &why);
        ok = economy::CopyOf(saves, d.save, SAVES_MOST, &why) && ok;
        if (!economy::ReadFile(read, &had) || had != HOW) { std::ofstream f(P(read), std::ios::binary | std::ios::trunc); f << HOW; }
        if (!ok) { const std::lock_guard<std::mutex> l(note_lock); note = why; }
    });
    due = {};
}
static void WithSave(bool fresh);
static void Daily() {                                             // the company's file as it is today
    if (dir.empty() || !refused.empty() || !company.Founded()) return; static std::string last;
    const std::string f = dir + "/days/" + economy::Today() + ".toml"; if (f == last) return; last = f;
    keeper.Add([f, c = company, in = dir + "/days"] {
        std::error_code e; if (fs::exists(P(f), e)) return; std::string why; if (!economy::SaveSafely(f, c.Save(), &why)) return;
        std::vector<fs::path> v; for (const auto& o : fs::directory_iterator(P(in), e)) if (o.path().extension() == ".toml") v.push_back(o.path()); std::sort(v.rbegin(), v.rend()); for (size_t i = 30; i < v.size(); i++) fs::remove(v[i], e);
    });
}
static economy::Later::Job record_job; static bool record_failed = false, record_told = false;
static void WriteRecord() {
    record_failed = false; record_job = [f = RecordFile(), stamp = Stamp(), r = record, now = NowFile(), fresh = left.empty() ? NewFile() + ".now" : left](std::string* why) {
        if (!economy::SaveSafely(f, stamp + r.Save(), why)) return false;
        Forget(now); Forget(fresh); return true;
    }; left.clear();
    later.Add(RECORD, record_job); kept.clear();
}
static void WithSave(bool fresh) { if (save.empty()) return; if (due.save != save) Older(); due = { save, Stamp(), record.Save(), dir.empty() ? home : dir, fresh }; }
static void KeepRecord() {
    std::string s = record.Save(); if (s == kept) return; kept = s;
    later.Add(KEPT, [f = NowFile(), s = std::move(s)](std::string* why) { return economy::SaveSafely(f, s, why); });
}
static void Trouble() {                                           // what could not be written since the last tick
    for (const auto& b : later.Failed()) {
        if (b.sort == COMPANY) { Unsaved(b.why); continue; } if (b.sort == RECORD) { record_failed = true; if (record_told) continue; record_told = true; }
        ml->Log(MOD, "what is kept of this save could not be written: %s", b.why.c_str()); if (b.sort == KEPT) kept.clear();      // once more in two seconds
    }
}
static void Again(bool now = false) {                             // what the disk would not take is tried every five seconds
    static uint64_t last = 0; const uint64_t t = GetTickCount64(); if (!now && t - last < 5000) return; last = t; const auto files = owed.All(); if (files.empty()) told_trouble = false;
    for (const std::string& f : files) later.Add(COMPANY, [f](std::string* why) { return owed.Again(f, why); });
    if (record_failed && record_job) { later.Add(RECORD, record_job); kept.clear(); record_failed = now; }
}
static void ReadRecord() {
    later.Wait(); keeper.Wait(); kept.clear(); if (save.empty()) { economy::SetBack(NowFile()); return; }
    std::string text, from, why; const bool whole = economy::LoadSafely(RecordFile(), &text, &from), same = whole && text.rfind(Stamp(), 0) == 0;
    std::vector<std::pair<std::string, std::string>> may;         // the texts it may be, the likeliest first, and the file of each
    if (same) may.push_back({ text, RecordFile() });
    else {
        std::string t; if (economy::KeptFor(dir.empty() ? home : dir, save, &t)) { may.push_back({ t, "" }); ml->Log(MOD, "the machines are known as they were with this save"); }
        // the first save of a new map may have been the one while closing. It is younger than what we kept then, and that is younger than what a deleted save of this name left
        std::error_code e; const std::string fresh = NewFile() + ".now", f = economy::Latest(NowFile(), fresh, save); const bool first = f.rfind(fresh, 0) == 0 && (!fs::exists(P(RecordFile()), e) || Time(f) >= Time(RecordFile()));
        if (first && economy::LoadSafely(f, &t, &from)) { may.push_back({ t, f }); left = f; } if (economy::LoadSafely(NowFile(), &t, &from)) may.push_back({ t, NowFile() }); if (whole) may.push_back({ text, RecordFile() });
    }
    bool read = false; for (const auto& [t, f] : may) { if (record.Load(t, &why)) { read = true; break; } ml->Log(MOD, "what is kept of this save could not be read: %s", why.c_str()); if (!f.empty()) economy::Aside(f); }
    if (std::error_code e; !whole && fs::exists(P(RecordFile()), e)) { ml->Log(MOD, "what is kept of this save is damaged, and so are its copies. It is put aside"); economy::Aside(RecordFile()); }
    if (read && !same) WriteRecord();
    WithSave(false);
}
static economy::Web web; static std::map<std::string, double> metrics; static std::set<std::string> counted; static bool heard = false;      // heard: a map has been open, so the other mods have said what they count
economy::Web& Web() { return web; }
static economy::Cents shop_paid = 0; economy::Cents& ShopPaid() { return shop_paid; }
static std::vector<std::string> Installed() { std::vector<std::string> v; for (const mods::Mod& m : mods::All()) { v.push_back(m.name); if (!m.title.empty()) v.push_back(m.title); } return v; }
static void Tell() { company.Here(Installed(), counted, heard); }
void Counts(const std::string& n) { if (counted.insert(n).second) Tell(); }
void Measure(const std::string& n, double have) { Counts(n); metrics[n] = have; }
const std::map<std::string, double>& Counted() { return metrics; }
static void ReadWeb() {
    catalog::made++; web = {}; std::vector<std::string> wrong;
    mods::Files("web.toml", [&](const mods::Mod& mod, const std::string& file) {
        std::string text, why; economy::Data d; if (!economy::ReadFile(file, &text)) return;
        if (!economy::Parse(text, &d, &why)) { wrong.push_back(mod.name + ": " + why); return; } const size_t had = wrong.size(); web.Read(d, mod.name, &wrong); for (size_t i = had; i < wrong.size(); i++) wrong[i] = mod.name + ": " + wrong[i];
    });
    for (const std::string& w : wrong) ml->Log(MOD, "the websites of %s", w.c_str());
}
static std::set<std::string> standing;                            // the names of the machines and buildings on the open map
static bool Stands(const std::string& building) { return std::any_of(standing.begin(), standing.end(), [&](const std::string& n) { return n.find(building) != std::string::npos; }); }
static void Look(uintptr_t site) { standing.clear(); char n[128]; for (size_t i = 0; i < game::Machines(site); i++) if (const uintptr_t m = game::Machine(site, i); m && game::Name(m, n, sizeof n)) standing.insert(n); }
static std::map<std::string, economy::Data> layouts;                // by contract: files that lay something out on the map
static std::set<std::string> failed;                              // to prepare. Tried again when the map is opened anew
static int tried = 0; constexpr int TRIES = 60;                    // once a second. A mod may say that it is too early: right after the opening the ground and the machines are not there yet
void Prepare(uintptr_t site) {
    const economy::Contract* c = company.Founded() ? company.Active(map) : nullptr; if (!c || record.laid.count(c->id) || failed.count(c->id) || !company.Lacks(*c).empty()) return;
    const auto l = layouts.find(c->id); if (l == layouts.end()) return;
    std::string why; const bool ok = api::Lay(site, *c, l->second, &why);
    if (!ok && ++tried < TRIES) return;
    tried = 0;
    if (!ok) { ml->Log(MOD, "the site of %s could not be prepared: %s", c->id.c_str(), why.c_str()); Tell(c->name + ": the site could not be prepared. mods/modloader.log says why"); failed.insert(c->id); return; }
    record.laid.insert(c->id);
    for (const economy::Table* t : l->second.All("machine")) { const auto at = t->Numbers("at"); const std::string item = t->Text("item"); if (at.size() != 2 || !fleet::Leave(site, item, at[0], at[1], (float)(t->Number("turned") * 0.0174532925))) ml->Log(MOD, "%s: no %s could be set down", c->id.c_str(), item.c_str()); }
}
static std::vector<std::string> present;                          // every map there is: its id, or "<workshop number>/"
static bool Present(const std::string& m) { return present.empty() || std::any_of(present.begin(), present.end(), [&](const std::string& p) { return p == m || (p.back() == '/' && m.rfind(p, 0) == 0); }); }
static void Offers() {                                            // reads what contracts the mods bring
    int n = 0; layouts.clear();
    for (const mods::Mod& mod : mods::All()) {
        std::error_code none;
        for (const auto& f : fs::directory_iterator(P(mod.folder) / "contracts", none)) {
            if (f.path().extension() != ".toml") continue;
            std::string text, why; economy::Data d; economy::Contract c;
            if (!economy::ReadFile(S(f.path()), &text) || !economy::Parse(text, &d, &why) || !economy::ReadContract(d, &c, &why)) { ml->Log(MOD, "contract %s: %s", S(f.path()).c_str(), why.c_str()); continue; }
            if (!d.All("piece").empty() || !d.All("machine").empty()) layouts[c.id] = d;
            if (Present(c.map)) n += company.Offer(c);
        }
    }
    if (n) Changed();
}
static std::vector<Place> places; const std::vector<Place>& Places() { return places; }
bool Is(const Place& p, const std::string& m) { return MapId(p.title) == m || (p.workshop && m.rfind(std::to_string(p.workshop) + "/", 0) == 0); }
static std::vector<std::string> installed;                        // the game's own maps, as the start screen lists them
// Five pieces of work are always out for bids. Where: at home, where one has been, and on the game's own maps.
static void Market() {
    if (!company.Founded() || !refused.empty() || web.jobs.empty()) return; size_t open = 0; for (const economy::Contract& c : company.Contracts()) open += c.stage == economy::Stage::tender; bool any = false;
    std::vector<std::string> maps(company.maps.begin(), company.maps.end()); for (const std::string& m : installed) if (std::find(maps.begin(), maps.end(), m) == maps.end()) maps.push_back(m);
    if (std::find(maps.begin(), maps.end(), company.home) == maps.end()) maps.push_back(company.home);
    for (int tries = 0; open < 5 && tries < 40; tries++) {
        const uint64_t no = company.NextTender(); economy::Dice d(economy::Seed(slug, no)); const economy::JobKind& k = web.jobs[d.Of(web.jobs.size())]; std::string at = maps[d.Of(maps.size())];
        if (!k.maps.empty()) at = k.maps[d.Of(k.maps.size())]; if (d.One() < .3 && k.maps.empty()) at = company.home;
        if (!k.building.empty()) { if (map.empty() || !Stands(k.building)) continue; at = map; }
        if (k.needs > company.reputation + 4) continue;           // a little out of reach may be seen
        if (std::any_of(company.Contracts().begin(), company.Contracts().end(), [&](const economy::Contract& c) { return c.map == at && c.name == k.name && (c.stage == economy::Stage::tender || c.stage == economy::Stage::offered || c.stage == economy::Stage::active); })) continue;
        economy::Contract c; if (web.Make(k, no, at, company.hour, &c) && company.Tender(c)) { open++; any = true; }
    }
    if (any) Changed();
}

void Init(const MLApi* api) { ml = api; catalog::Init(ml, MOD); }
void Leave() {                                                    // who leaves a company forgets it: what the disk refuses then is owed
    if (dirty && !Write() && dirty) { std::string why; owed.Put(CompanyFile(), company.Save(), &why); dirty = false; } Again();
}
static const char* const DIR = "economy";
static const PlannerApi* planner; static const HandToolsApi* hand;
const PlannerApi* Planner() { return planner; } const HandToolsApi* HandTools() { return hand; }
void Meet() {
    planner = PlannerBind(); hand = HandToolsBind();
    if (planner) planner->PriceFrom([](const char* item) { return item ? Price(item) : -1.; });
}
static bool ReadFirm(const std::string& d, economy::Company* c, std::string* why) {      // false: there is a file, and it cannot be read
    later.Wait(); std::string text; *c = {}; why->clear(); const std::string f = d + "/company.toml";
    if (owed.Get(f, &text)) return c->Load(text, why);
    std::error_code e; if (fs::exists(P(f), e)) *why = "neither the file nor its backups are whole"; return why->empty();
}
static std::string Profile() {                                    // the player's folder while no save names it: the one played in last
    std::error_code e; char roaming[MAX_PATH] = ""; GetEnvironmentVariableA("APPDATA", roaming, sizeof roaming); std::string best; fs::file_time_type last{};
    if (*roaming) for (const auto& d : fs::directory_iterator(fs::path(roaming) / "Dirt Town", e)) {
        const std::string n = S(d.path().filename()); if (!d.is_directory(e) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos) continue;
        const auto t = fs::last_write_time(d.path(), e); if (best.empty() || t > last) { last = t; best = S(d.path() / DIR); }
    }
    return best;
}
std::string Stem(const std::string& path) { return S(P(path).stem()); }

// ---- the maps' own names
static std::map<std::string, std::string> titles;                 // title: id
static void ReadMaps() { titles.clear(); std::string text, why; economy::Data d; if (economy::ReadFile(home + "/maps.toml", &text) && economy::Parse(text, &d, &why)) for (const economy::Table* t : d.All("map")) titles[t->Text("title")] = t->Text("id"); }
static void Learn(const std::string& t, const std::string& id) {
    if (t.empty() || id.empty() || (titles.count(t) && titles[t] == id)) return;
    titles[t] = id; economy::Data d; for (const auto& [a, b] : titles) d.Add("map").Set("title", a).Set("id", b); std::string why; economy::SaveSafely(home + "/maps.toml", Write(d), &why);
}
std::string Guess(const std::string& t) {
    std::string id; for (char c : t) id += isalnum((unsigned char)c) ? (char)tolower(c) : id.empty() || id.back() == '_' ? (char)0 : '_'; std::erase(id, (char)0); while (!id.empty() && id.back() == '_') id.pop_back(); return id;
}
std::string MapId(const std::string& t) { const auto i = titles.find(t); return i != titles.end() ? i->second : Guess(t); }
std::string MapName(const std::string& id) {
    for (const auto& [t, i] : titles) if (i == id) return t;
    std::string n = id.substr(id.rfind('/') + 1); bool up = true; for (char& c : n) { if (c == '_') c = ' '; else if (up) c = (char)toupper(c); up = c == ' '; } return n;
}

// ---- companies
static std::string FirmDir(const std::string& s) { return home + "/companies/" + s; }
static std::vector<std::string> Slugs() {
    later.Wait(); std::vector<std::pair<fs::file_time_type, std::string>> v; std::error_code e;
    for (const auto& f : fs::directory_iterator(P(home + "/companies"), e)) if (f.is_directory(e)) { const std::string n = S(f.path().filename()); if (n[0] != '.' && Time(FirmDir(n) + "/company.toml") != fs::file_time_type{}) v.push_back({ Time(FirmDir(n) + "/company.toml"), n }); }
    std::sort(v.rbegin(), v.rend()); std::vector<std::string> out; for (auto& [t, n] : v) out.push_back(n); return out;
}
std::vector<Firm> Firms() {
    std::vector<Firm> v;
    for (const std::string& s : Slugs()) { economy::Company c; Firm f; f.slug = s; if (!ReadFirm(FirmDir(s), &c, &f.bad)) f.name = s; else { f.name = c.name; f.home = c.home; f.money = c.Money(); f.owed = c.Owed(); f.reputation = c.reputation; f.hour = c.hour; f.machines = c.Fleet().size(); f.jobs = (size_t)c.Working(); } v.push_back(f); }
    return v;
}
static bool Was(const std::string& s) {                            // a company of that name was closed. Other mods keep what is theirs by this word, and the new one must not come into it
    std::error_code e; for (const auto& d : fs::directory_iterator(P(home + "/companies/.closed"), e)) { const std::string n = S(d.path().filename()); if (n.size() > s.size() + 1 && n.rfind(s + "-", 0) == 0 && n.find_first_not_of("-0123456789", s.size()) == std::string::npos) return true; }
    return false;
}
static std::string FreeSlug(const std::string& name) {
    std::string b; for (char c : name) if (isalnum((unsigned char)c)) b += (char)tolower(c); else if (!b.empty() && b.back() != '_') b += '_'; while (!b.empty() && b.back() == '_') b.pop_back();
    if (b.empty()) b = "company"; b = b.substr(0, 40); std::string s = b; std::error_code e; for (int k = 2; fs::exists(P(FirmDir(s)), e) || Was(s); k++) s = b + "_" + std::to_string(k); return s;
}
void Root(const std::string& a_save) {
    const std::string at = a_save.empty() ? home.empty() ? Profile() : home : S(P(a_save).parent_path().parent_path() / DIR); if (at.empty() || at == home) return;
    home = at; ReadMaps();
}
static void LookAgain() { mods::Look(S(P(home).parent_path())); catalog::Read(home + "/prices.toml"); ReadWeb(); }
const std::string& Slug() { return slug; }
void Exit() { Leave(); company = {}; dir.clear(); slug.clear(); refused.clear(); dirty = false; }
bool Enter(const std::string& s) {
    Exit(); slug = s; dir = FirmDir(s);
    if (!ReadFirm(dir, &company, &refused)) { ml->Log(MOD, "company not read: %s", refused.c_str()); ml->Toast("The company's file cannot be read. It is left as it is"); return false; }
    company.market.key = s; LookAgain(); Tell(); company.SetBanks(web.banks); Offers(); Market(); Daily(); return true;
}
economy::Cents StartMoney(Start s) { return s == PLENTY ? 500000000 : 5000000; }
economy::Cents StartLoan(Start s) { return s == LENT ? 25000000 : 0; }
static std::string Begun(const std::string& d) { return d + "/begun.toml"; }
static void Claim() {                                             // the open save is this company's and nobody else's
    std::error_code e; if (!dir.empty()) fs::remove(P(Begun(dir)), e);
    if (save.empty()) { std::string why; if (company.Founded()) { economy::Data d; d.top.Set("map", map).Set("title", title); economy::SaveSafely(Begun(dir), Write(d), &why); } return; }
    const std::string n = Stem(save);
    for (const std::string& s : Slugs()) if (s != slug) { economy::Company c; std::string why; if (ReadFirm(FirmDir(s), &c, &why) && c.saves.erase(n)) owed.Put(FirmDir(s) + "/company.toml", c.Save(), &why); }
    if (company.Founded() && company.saves.insert(n).second) Changed();
}
// A map begun but not saved yet: the company notes it, for the game may save it only when we are not asked any more.
void Adopt(const std::vector<game::SiteRow>& rows) {
    installed.clear(); present.clear(); places.clear(); for (const auto& r : rows) { places.push_back({ r.title, r.workshop, r.by, r.size }); if (!r.workshop && r.by.empty()) installed.push_back(MapId(r.title)); present.push_back(r.workshop ? std::to_string(r.workshop) + "/" : MapId(r.title)); }
    std::set<std::string> owned; const auto all = Slugs(); std::error_code e;
    for (const std::string& s : all) { economy::Company c; std::string why; if (ReadFirm(FirmDir(s), &c, &why)) owned.insert(c.saves.begin(), c.saves.end()); }
    for (const std::string& s : all) {
        const std::string f = Begun(FirmDir(s)); std::string text, why; economy::Data d; if (!economy::ReadFile(f, &text) || !economy::Parse(text, &d, &why)) continue;
        std::string best; auto last = Time(f);
        for (const auto& r : rows) if (MapId(r.title) == d.top.Text("map") || r.title == d.top.Text("title")) for (const auto& v : r.saves) if (Time(v.file) > last && !owned.count(Stem(v.file))) { last = Time(v.file); best = Stem(v.file); }
        if (!best.empty()) {                                      // what was built there goes with that save, before another new map of the same name is begun
            std::string m = d.top.Text("map"); std::replace(m.begin(), m.end(), '/', '-'); const std::string to = FirmDir(s) + "/saves/" + best + ".toml", from = FirmDir(s) + "/saves/new-" + m + ".toml.now"; std::error_code no;
            if (!fs::exists(P(to), no) && !fs::exists(P(to + ".now"), no)) { no.clear(); fs::rename(P(from), P(to + ".now"), no); } Forget(from);
        }
        economy::Company c; if (!best.empty() && ReadFirm(FirmDir(s), &c, &why)) { c.saves.insert(best); owned.insert(best); if (s == slug) company.saves.insert(best); owed.Put(FirmDir(s) + "/company.toml", c.Save(), &why); }
        fs::remove(P(f), e);
    }
}
void Arrived(const std::vector<game::SiteRow>& rows) {
    if (!company.Founded() || !refused.empty()) return; later.Wait(); bool any = false;
    for (const auto& r : rows) for (const auto& s : r.saves) if (const std::string n = Stem(s.file); company.saves.count(n)) {
        const std::string f = dir + "/saves/" + n + ".toml", id = MapId(r.title), stamp = "# with the save of " + std::to_string((long long)Time(s.file).time_since_epoch().count()) + "\n"; std::string text, from, why;
        if (economy::LoadSafely(f, &text, &from) && text.rfind(stamp, 0) == 0) continue;      // left without saving, or we were told
        economy::Record last; if (!economy::LoadSafely(f + ".now", &text, &from) || !last.Load(text, &why)) continue;
        for (const auto& [tag, t] : last.Tags()) if (const economy::Asset* a = company.Find(t.asset); a && a->where == economy::Where::road && a->to == id && !company.Left(a->id, id)) { company.Arrive(a->id, nullptr); any = true; }
    }
    if (any) Write();
}
// ---- the game's own jobs and sales: paid once for each play-through, whichever save of it is loaded
static uintptr_t open_site = 0; static std::vector<bool> tasks_done; static std::vector<std::pair<std::string, economy::Cents>> just; static unsigned just_at = 0;
static std::string Key(uintptr_t site, size_t i) { std::vector<economy::Task> all; for (size_t k = 0; k <= i; k++) all.push_back(game::TaskOf(site, k)); return economy::TaskKeys(all)[i]; }
static void Settle(uintptr_t site) {                              // a map is open: what it shows as done has been paid
    tasks_done.clear(); just.clear(); std::vector<std::string> done; const size_t n = game::Tasks(site);
    for (size_t i = 0; i < n; i++) { tasks_done.push_back(game::TaskDone(site, i)); if (tasks_done[i]) done.push_back(Key(site, i)); }
    if (record.world.empty()) {                                   // written now, as it goes with the save that is open: what is done from here on may never be saved
        record.world = std::to_string((long long)std::chrono::system_clock::now().time_since_epoch().count()); if (!save.empty()) WriteRecord();
    }
    if (company.Founded()) company.Settled(record.world, done, std::llround(record.sold));
}
static void WatchTasks(uintptr_t site) {
    const size_t n = game::Tasks(site); if (n != tasks_done.size()) { Settle(site); return; }
    for (size_t i = 0; i < n; i++) if (const bool d = game::TaskDone(site, i); d != tasks_done[i]) { tasks_done[i] = d; if (const economy::Task t = game::TaskOf(site, i); d && t.pays > 0) { just.push_back({ Key(site, i), t.pays }); just_at = ticks; } }
    if (!just.empty() && ticks - just_at > 60) just.clear();      // the game did not pay for it
}
static void JobPay(economy::Cents came) {
    economy::Cents sum = 0; for (const auto& [key, pays] : just) sum += pays; const double part = sum > came ? (double)came / (double)sum : 1; bool twice = false;      // should the game pay less than its list says, so do we
    for (const auto& [key, pays] : just) twice |= !company.PayTask(record.world, key, std::llround((double)pays * part), map);
    just.clear(); if (came > sum + 1) company.Till(came - sum, "Job pay", map);       // what is left was no job we know
    if (twice) Tell("You were paid for this job before you went back to the older save. It is not paid twice");
    WriteSoon();                                                  // at once: the save will show it as done
}
static void Sold(economy::Cents came) {
    static ULONGLONG told = 0; economy::Cents sold = std::llround(record.sold); const economy::Cents paid = company.PaySold(record.world, &sold, came, map); record.sold = (double)sold;
    if (paid < came && GetTickCount64() - told > 60000) { told = GetTickCount64(); Tell("You sold this much before you went back to the older save. Sales pay again after that"); }
}
bool Create(const std::string& name, const std::string& home_map, Start start, std::string* why) {
    if (home.empty()) Root(""); if (home.empty()) { *why = "The player's folder is not known yet"; return false; }
    Leave(); LookAgain(); economy::Company c; c.SetBanks(web.banks); c.Found(name, home_map, StartMoney(start)); if (StartLoan(start)) c.Lend(StartLoan(start), .006, 60, web.banks.empty() ? "" : web.banks[0].id);
    const std::string s = FreeSlug(name); if (!economy::SaveSafely(FirmDir(s) + "/company.toml", c.Save(), why)) return false;
    const bool ok = Enter(s); if (ok && !map.empty()) { kept.clear(); if (save.empty()) KeepRecord(); else WriteRecord(); Claim(); Settle(open_site); } return ok;
}
bool Close(const std::string& s) {
    if (s == slug) Exit(); later.Wait(); const std::string f = FirmDir(s) + "/company.toml"; std::error_code e; fs::create_directories(P(home + "/companies/.closed"), e); e.clear();
    fs::rename(P(FirmDir(s)), P(home + "/companies/.closed/" + s + "-" + std::to_string((long long)fs::file_time_type::clock::now().time_since_epoch().count())), e); if (!e) owed.Drop(f); return !e;
}
void Chose(bool with, const std::string& t) { picked = with; asked = t; shut.clear(); }
void AtStart() { if (picked) shut = asked; picked = false; }      // no map opened in between
const std::string& Shut() { return shut; }
static std::string next_map; void Next(const std::string& m) { next_map = m; } const std::string& Next() { return next_map; }
bool Anyones(const std::string& f) { const std::string n = Stem(f); for (const std::string& s : Slugs()) { economy::Company c; std::string why; if (!ReadFirm(FirmDir(s), &c, &why) || c.saves.count(n)) return true; } return false; }      // one that cannot be read may own it
bool Mine(const std::string& f) { return company.saves.count(Stem(f)) != 0; }

static bool waiting = false;                                       // for the player's folder
bool Waiting(uintptr_t site) {
    static unsigned n = 0; if (!waiting || ++n % 60) return false; char file[512], name[128], slot[512];
    return game::SiteFiles(site, file, slot, name, 512, 512, 128) && (*slot || !Profile().empty());
}
void Site(uintptr_t site) {
    game::Pause(false); Leave(); waiting = false; Older(); keeper.Wait(); if (record_failed) { Again(true); later.Wait(); later.Failed(); } record_job = nullptr; record_failed = record_told = false;
    char file[512], name[128], slot[512]; map.clear(); title.clear(); save.clear(); ticks = 0; metrics.clear(); standing.clear(); failed.clear(); tried = 0; api::Laid(); record.Clear(); heard = true;
    if (!game::SiteFiles(site, file, slot, name, 512, 512, 128)) return;                          // the start screen: the company one is in stays open there
    if (!*file) return;
    Root(slot); if (home.empty()) { ml->Log(MOD, "the player's folder is not known: Economy waits until this map is saved"); waiting = true; return; }
    const fs::path f = P(file); const std::string stem = S(f.stem()), in = S(f.parent_path().filename());
    map = stem == in ? stem : in + "/" + stem; title = name; save = slot; written = Time(save); Learn(title, map);
    std::string owner; const std::string n = save.empty() ? "" : Stem(save);
    if (!n.empty() && Mine(save)) owner = slug;
    else if (!n.empty()) for (const std::string& s : Slugs()) { economy::Company c; std::string why; if (ReadFirm(FirmDir(s), &c, &why) && c.saves.count(n)) { owner = s; break; } }
    if (owner.empty() && !n.empty()) for (const std::string& s : Slugs()) if (std::string t; economy::KeptFor(FirmDir(s), save, &t)) { owner = s; break; }      // an older save that was put into a new slot
    if (owner.empty() && picked) owner = slug;
    picked = false; shut.clear();
    if (owner.empty()) { Exit(); LookAgain(); } else Enter(owner);
    if (company.Founded() && company.home != map && company.home == Guess(title)) { company.home = map; Changed(); }      // it was chosen by its title before anyone had been there
    if (company.Founded() && company.estate.Arrive(map, Guess(title), std::count_if(places.begin(), places.end(), [](const Place& p) { return p.title == title; }) < 2, &company.Done())) Changed();      // so is land
    if (company.Founded()) Claim();
    open_site = site; ReadRecord(); Settle(site);
    ml->Log(MOD, "map %s, save '%s', company '%s'", map.c_str(), n.c_str(), company.name.c_str());
}
void Tick(uintptr_t site) {
    Trouble(); Again(); if (const std::lock_guard<std::mutex> l(note_lock); !note.empty()) { ml->Log(MOD, "this save could not be put with the older ones: %s", note.c_str()); note.clear(); } if (map.empty()) return;
    ticks++; if (ticks % 300 == 0) catalog::Tick();
    game::Pause(company.Founded() && refused.empty() && company.Active(map));       // under a contract only the contract's goals count
    WatchTasks(site);
    if (company.Founded() && refused.empty()) {                   // the game's balance is the company's money
        static const char* const WHY[] = { "", "", "Machine recovery", "Delivery", "Station shop" }; int64_t moved[game::TILL_KINDS];
        if (game::Till(site, company.Money(), moved)) {
            if (moved[game::TILL_JOBS] > 0) JobPay(moved[game::TILL_JOBS]);
            if (moved[game::TILL_SOLD] > 0) Sold(moved[game::TILL_SOLD]);
            for (int k = game::TILL_RECOVERY; k < game::TILL_KINDS; k++) if (moved[k]) { if (k == game::TILL_SHOP) shop_paid = std::max<economy::Cents>(0, shop_paid - moved[k]); company.Till(moved[k], WHY[k], map); }
            Changed();
        }
    } else game::TillBack(site);
    if (ticks % 60 == 0) {
        char file[512], name[128], slot[512];                     // saving to another slot takes the record along
        if (game::SiteFiles(site, file, slot, name, 512, 512, 128) && *slot && save != slot) { save = slot; written = {}; Claim(); }
        if (const auto t = save.empty() ? written : Time(save); t != written) { written = t; WriteRecord(); WithSave(true); if (company.Founded()) fleet::Saved(); Daily(); }
        if (company.Founded()) {
            company.Pass(map, 60 / WORK_HOUR);
            if (const economy::Contract* c = company.Active(map); c && (!layouts.count(c->id) || record.laid.count(c->id))) for (const auto& [m, have] : metrics) company.Measure(map, m, have);
            if (ticks % 600 == 0) { Look(site); Market(); }
            static std::string told; if (const economy::Contract* c = company.Active(map); !c || !c->Ready()) told.clear(); else if (told != c->id) {      // once each time it gets there
                told = c->id; char k[32] = ""; ml->KeyName(MOD, "company", k, sizeof k); Tell(c->name + ": the work is done. Hand it over on BidBoard" + (*k ? std::string(", ") + k : "")); }
            for (const std::string& n : company.News()) Tell(n);
            if (ticks % 3600 == 0) Changed();                     // the hours, once a minute
        }
    }
    if (ticks % 60 == 0 && !due.save.empty() && economy::Settled(due.save, 3)) Older();
    if (ticks % 120 == 30 && ticks > 240) KeepRecord();
    if (dirty && ticks - dirty_at > 60) WriteSoon();
}
}

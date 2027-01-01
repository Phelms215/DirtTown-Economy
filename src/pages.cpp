#include "pages.h"
#include "border.h"
#include "browser.h"
#include "catalog.h"
#include "fleet.h"
#include "help.h"
#include "host.h"
#include "hq.h"
#include "screen.h"
#include "sell.h"
#include "sites.h"
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace pages {
using namespace economy; using Where = pages::Where; using ui::Row; using ui::Note; using ui::Button; using ui::Named; using ui::Reached; using ui::Count; using ui::Hours;
static std::string open, said; static ULONGLONG said_at = 0;
const std::string& Saying() { static const std::string none; return GetTickCount64() - said_at < 7000 ? said : none; }
void Hush() { said.clear(); }
void Unfold() { open.clear(); ui::Unsure(); }
void Say(const std::string& s) { if (s.empty()) return; said = s; said_at = GetTickCount64(); }
void Said() { if (!said.empty() && GetTickCount64() - said_at < 9000) Note(said, paper::kRed); }
bool Fold(const std::string& id, const std::string& left, const std::string& right, ImU32 c) { if (ui::Pick(id.c_str(), left, right, open == id, c)) { open = open == id ? "" : id; ui::Unsure(); } return open == id; }
void Next() { ImGui::SameLine(0, 8 * paper::S()); }

// ---- the maps, as the start screen lists them
static const game::SiteRow* RowOf(const Where& w, const std::string& map, int* at) {
    if (w.rows) for (size_t i = 0; i < w.rows->size(); i++) { const auto& r = (*w.rows)[i]; if (host::MapId(r.title) == map || (r.workshop && map.rfind(std::to_string(r.workshop) + "/", 0) == 0)) { *at = (int)i; return &r; } }
    return nullptr;
}
static std::vector<int> Ours(const game::SiteRow& r, bool (*ours)(const std::string&) = host::Mine) {             // the company's saves there, the newest first
    namespace fs = std::filesystem; std::vector<std::pair<fs::file_time_type, int>> v;
    for (size_t i = 0; i < r.saves.size(); i++) if (ours(r.saves[i].file)) { std::error_code e; const std::string& f = r.saves[i].file; const auto t = fs::last_write_time(fs::path(std::u8string(f.begin(), f.end())), e); v.push_back({ e ? fs::file_time_type{} : t, (int)i }); }
    std::sort(v.rbegin(), v.rend()); std::vector<int> out; for (const auto& p : v) out.push_back(p.second); return out;
}
static void Closed(bool on_maps) {                                // the game drops back to the start screen without a word
    if (host::Shut().empty()) return;
    Note("The game did not open your save of " + host::Shut() + ". That happens when a mod that changes this map was added, updated or removed since. Put the mods back as they were to go on with it" + (on_maps ? ", or start the map over below." : ". Or start the map over under Maps."), paper::kRed); ui::Gap();
}
static void Go(const Where& w, int site, int save) { host::Chose(true, save < 0 ? "" : (*w.rows)[(size_t)site].title); *w.go = { save < 0 ? game::Choice::NEW : game::Choice::LOAD, site, std::max(0, save) }; }
// ---- packing: what comes along to another map
static struct { std::string to; std::set<std::string> on; bool clear = false; std::string theirs; } pack;      // theirs: what to know about one that belongs to the map
static void PackFor(const std::string& map) {
    const economy::Company& c = host::Company(); pack = {}; pack.to = map; pack.clear = c.Active(map) && map != c.home && !c.leave.count(map); browser::Go("office/pack");
}
void Visit(const Where& w, const std::string& map, const char* word) {
    int i = 0; if (w.rows && !RowOf(w, map, &i)) { Note("That map is not installed."); return; }
    if (Button(word, true)) PackFor(map);
}
static bool Open(const Where& w, const std::string& map) {        // to where one left off there, or afresh
    int i = 0; const game::SiteRow* r = RowOf(w, map, &i); if (!r) { Say(host::MapName(map) + " is not installed"); return false; }
    const auto mine = Ours(*r); Go(w, i, mine.empty() ? -1 : mine[0]); return true;
}
static void Plainly(const Where& w, const std::string& map) {     // the same without a company: to the newest save that is no company's, or afresh
    int i = 0; const game::SiteRow* r = RowOf(w, map, &i); if (!r) return; const auto v = Ours(*r, [](const std::string& f) { return !host::Anyones(f); });
    host::Chose(false, v.empty() ? "" : r->title); *w.go = { v.empty() ? game::Choice::NEW : game::Choice::LOAD, i, v.empty() ? 0 : v[0] };
}
void Onward(const Where& w, bool plain) { const std::string to = host::Next(); host::Next(""); if (to.empty()) return; if (plain) Plainly(w, to); else if (host::Company().Founded()) Open(w, to); }
static void Packing(const Where& w) {
    economy::Company& c = host::Company(); const std::string to = pack.to;
    if (w.site && fleet::Packing()) { Note("The machines are being loaded up."); return; }
    const Contract* k = c.Active(to); ui::Sub("To " + host::MapName(to) + (k ? ": " + k->name : to == c.home ? ", your home map" : "")); if (k) for (const Goal& g : k->goals) if (!g.Met()) Row(Named(g), Reached(g));
    std::vector<std::string> ids; int there = 0, picked = 0; bool abroad = false; std::vector<const Asset*> list[4];
    for (const Asset& a : c.Fleet()) {
        if ((a.where == economy::Where::map && a.map == to) || (a.where == economy::Where::road && a.to == to)) { list[0].push_back(&a); there += a.parks; continue; }
        const bool with = w.site && fleet::Stands(a.id); list[with ? 1 : a.where == economy::Where::depot ? 2 : 3].push_back(&a); if (!pack.on.count(a.id)) continue; ids.push_back(a.id); picked += a.parks; abroad |= a.where == economy::Where::map && !with;
    }
    const int room = fleet::MOST - there; static const char* const PART[] = { "There already, or on the way", "On this map", "At the depot", "On other maps" };
    if (c.Fleet().empty()) Note("The company has no machines yet."); else Note("Tick what comes along. The rest stays where it is.");
    for (int p : { 1, 2, 3, 0 }) if (!list[p].empty()) {
        ui::Sub(PART[p]); if (p && list[p].size() > 1) { const bool all = std::all_of(list[p].begin(), list[p].end(), [](const Asset* a) { return pack.on.count(a->id) != 0; }); ImGui::PushID(p); if (Button(all ? "None of them" : "All of them")) for (const Asset* a : list[p]) if (all) pack.on.erase(a->id); else if (!pack.on.count(a->id) && (!a->parks || picked < room)) { pack.on.insert(a->id); picked += a->parks; } ImGui::PopID(); }
        for (const Asset* a : list[p]) {
            const std::string name = a->name + ", no. " + a->id.substr(a->id.rfind(':') + 1) + (p == 3 ? a->where == economy::Where::road ? ", on the way to " + host::MapName(a->to) : ", " + host::MapName(a->map) : ""); if (!p) { Row(name, a->where == economy::Where::road ? "on the way" : "there"); continue; }
            const bool on = pack.on.count(a->id) != 0; const Cents fee = fleet::Fare({ a->id }, to); ImGui::PushID(a->id.c_str());
            if (ui::Check("##on", name, fee ? Dollars(fee) : "free", on, on || !a->parks || picked < room)) { if (on) pack.on.erase(a->id); else pack.on.insert(a->id); } ImGui::PopID();
        }
    }
    ui::Gap(); Row("Vehicles and trailers there with these", std::to_string(there + picked) + " of " + std::to_string(fleet::MOST), picked > room ? paper::kRed : paper::kInk); Row("Transport", Dollars(fleet::Fare(ids, to)));
    if (abroad) Note("What comes from a map that is not open arrives empty: what lies in its bed stays behind.");
    if (!list[1].empty()) Note("Machines on this map take along what lies in their beds, and what is hitched to them.");
    if (to != c.home) {
        ui::Sub("The machines that belong to " + host::MapName(to)); if (const int hit = ui::Choice({ "Leave them there", "Clear them out" }, pack.clear ? 1 : 0, 60); hit >= 0) pack.clear = hit == 1;
        Note(pack.clear ? "They are taken away when the map opens, and do not come back in that save. Your own stay, and so does what a contract left there." : "They stand where they always did, and count towards the 20 vehicles the game has room for.");
    }
    if (w.site) for (const std::string& id : ids) if (const Asset* a = c.Find(id); a && !fleet::Free(w.site, id)) if (game::CanGetOut()) Note("You sit in the " + a->name + ". You get out of it by yourself when it goes."); else Note("You sit in the " + a->name + ". Get out of it before you go: close this window, get out, and press " + help::Key("company") + " again. What you ticked stays ticked.", paper::kRed);
    if (!pack.theirs.empty()) Note(pack.theirs);
    ui::Gap(); std::string why; auto Do = [&](bool leave) { if (picked > room) { Say("That is more than the map has room for"); return false; } if (to != c.home) { if (pack.clear) { c.clear.insert(to); c.leave.erase(to); } else { c.clear.erase(to); if (c.Active(to)) c.leave.insert(to); } } host::Changed(); if (fleet::Pack(w.site, ids, to, leave, &why)) { pack.on.clear(); return true; } Say(why); return false; };
    if (w.rows) { if (Button("Go to " + host::MapName(to), true) && Do(true)) Open(w, to); return; }
    if (game::CanLeave()) { if (Button("Save, and go to " + host::MapName(to), true) && Do(true)) screen::Close(); Next(); }
    if (!ids.empty() && Button("Send these ahead")) { if (Do(false)) { host::Next(to); Say("They are on their way. When you leave this map, " + host::MapName(to) + " opens"); } }
}

// ---- at the edge of the map: where to go from here
bool Leave(const Where& w) {
    static char find[48] = ""; if (!w.site) return false; const economy::Company& c = host::Company(); const bool firm = c.Founded(); std::string to; bool gone = false;
    if (border::Stopped()) { Note("This is the edge of the map: you go no further here.", paper::kInk); if (Button(border::Turns() ? "Stay here, and turn around" : "Stay here", true)) return true; if (!border::Turns()) Note("What lies on your truck is not tied down, so you have to turn around by yourself."); ui::Gap(); }
    if (firm) sell::Page(w.site);
    if (!game::CanLeave()) { Note("Economy cannot leave a map by itself on this version of the game. Leave it by the Escape menu."); return false; }
    if (firm && fleet::Packing()) { Note("The machines are being loaded up."); return false; }
    Note(firm ? "Choose a map. Then you tick the machines that come along, and the game saves before you go." : "The game saves this map first, then the other one opens: your newest save there, or a new one. Without a company no machines come along.");
    const auto& all = host::Places(); auto There = [&](const std::string& m) { return std::any_of(all.begin(), all.end(), [&](const host::Place& p) { return host::Is(p, m); }); };
    std::set<std::string> done{ host::Map() }; int n = 0;
    auto Line = [&](const std::string& map, const std::string& name, const std::string& right) {
        ImGui::PushID(n++); if (firm) { if (ui::Pick("##to", name, right, false)) to = map; } else if (Fold("leave:" + map, name, right)) { if (Button("Save, and go to " + name, true)) { host::Next(map); game::Leave(w.site); gone = true; } ui::Gap(); } ImGui::PopID();
    };
    if (firm) {
        if (!host::AtHome()) { ui::Sub("Home"); done.insert(c.home); if (all.empty() || There(c.home)) Line(c.home, host::MapName(c.home), "home"); else Row(host::MapName(c.home), "not installed"); }
        bool any = false; for (const Contract& k : c.Contracts()) if (k.stage == Stage::active && !k.Supply() && k.map != host::Map()) { if (!any) ui::Sub("Contracts under way"); any = true; done.insert(k.map); if (all.empty() || There(k.map)) Line(k.map, host::MapName(k.map), k.name); else Row(host::MapName(k.map) + ", not installed", k.name); }
    }
    ui::Sub("Other maps"); if (all.empty()) { Note("Which maps are installed is known once you have been on the start screen."); } else ui::Field("##find", find, sizeof find, "Search the maps");
    for (const host::Place& p : all) if (std::none_of(done.begin(), done.end(), [&](const std::string& m) { return host::Is(p, m); }) && p.title != host::MapTitle() && ui::Has(p.title, find)) { const std::string id = host::MapId(p.title); Line(id, p.title, firm && c.maps.count(id) ? "been there" : ""); }
    if (!to.empty()) { PackFor(to); for (const std::string& id : border::Along(w.site, &pack.theirs)) pack.on.insert(id); }
    return gone;
}

bool Founding(const Where& w) {
    static char name[48] = "", find[48] = ""; static std::string home; static int start = host::MODEST;
    Note("The money, the machines and the reputation belong to the company. They are the same on every map and in every save.");
    ui::Sub("Name"); ui::Field("##name", name, sizeof name, "Name of the company");
    ui::Sub("Home map");
    if (w.rows) {
        Note("The depot and the headquarters are there. You can move them later."); ui::Field("##find", find, sizeof find, "Search the maps");
        if (ImGui::BeginChild("##homes", ImVec2(0, 170 * paper::S()))) for (const auto& r : *w.rows) if (ui::Has(r.title, find)) { const std::string id = host::MapId(r.title); ImGui::PushID((int)(&r - w.rows->data())); if (ui::Pick("##m", r.title, home == id ? "home" : r.size, home == id)) home = id; ImGui::PopID(); }
        ImGui::EndChild();
    } else { home = host::Map(); Note("The map you are on now, " + host::MapTitle() + ", becomes its home, and this save belongs to the company from now on. The machines that stand here belong to the site, not to you."); }
    ui::Sub("Starts with"); 
    if (const int hit = ui::Choice({ "Own money", "A bank loan", "Plenty" }, start, 40); hit >= 0) start = hit;
    const Cents own = host::StartMoney((host::Start)start), lent = host::StartLoan((host::Start)start);
    Row("Own money", Dollars(own)); if (lent) { Row("Loan from the bank", Dollars(lent)); Row("Payment for each day of 8 hours", Dollars(economy::Company::Payment(lent, .006, 60))); }
    ui::Gap(); const std::string n = ui::Trim(name); Said();
    if (n.empty()) { ui::Dim("Give it a name first"); return false; } if (home.empty()) { ui::Dim("Choose its home map"); return false; }
    if (!Button("Found the company", true)) return false;
    std::string why; if (!host::Create(n, home, (host::Start)start, &why)) { Say(why); return false; }
    name[0] = 0; browser::Fresh(); return true;
}

static void Loads(const Contract& k) { ui::Sub(k.name); Row("For " + k.client + ", at the edge of any map", Count(std::floor(k.goals[0].have)) + " of " + Count(k.goals[0].need)); Row("Time", k.hours > 0 ? Hours(k.worked) + " of " + Hours(k.hours) : Hours(k.worked)); }
static void Overview(const Where& w) {
    if (w.rows) Closed(false);
    economy::Company& c = host::Company();
    Row("Money", Dollars(c.Money()), c.Money() < 0 ? paper::kRed : paper::kInk); if (c.Owed()) Row("Owed to banks", Dollars(c.Owed()), paper::kRed);
    Row("Reputation", Count(c.reputation)); Row("Home map", host::MapName(c.home)); Row("Time worked", "day " + Count(std::floor(c.hour / DAY) + 1) + ", " + Hours(std::fmod(c.hour, DAY)));
    Row("Contracts under way", std::to_string(c.Working()) + " of " + std::to_string(c.Jobs()));
    if (w.rows) {
        for (const Contract& k : c.Contracts()) if (k.stage == Stage::active && k.Supply()) Loads(k); else if (k.stage == Stage::active) { ImGui::PushID(k.id.c_str()); ui::Sub(k.name); Row(host::MapName(k.map), k.hours > 0 ? Hours(k.worked) + " of " + Hours(k.hours) : Hours(k.worked)); Visit(w, k.map, "Go to the site"); ImGui::PopID(); }
        ui::Sub("Home"); ImGui::PushID("home"); Visit(w, c.home, "Go to the home map"); ImGui::PopID(); return;
    }
    ui::Sub(host::MapTitle());
    if (const Contract* k = c.Active(host::Map())) { Row(k->name, k->hours > 0 ? Hours(k->worked) + " of " + Hours(k->hours) : Hours(k->worked)); for (const Goal& g : k->goals) Row((g.Met() ? "+ " : "- ") + Named(g), Reached(g)); }
    else Note("You have no contract on this map. The map's own jobs still pay the company.");
    if (host::Company().Active(host::Map())) Note("The map's own jobs rest until this contract is done.");
    for (const Contract& k : c.Contracts()) if (k.stage == Stage::active && k.Supply()) Loads(k); else if (k.stage == Stage::active && k.map != host::Map()) { ImGui::PushID(k.id.c_str()); ui::Sub(k.name); Row(host::MapName(k.map), k.hours > 0 ? Hours(k.worked) + " of " + Hours(k.hours) : Hours(k.worked)); Visit(w, k.map, "Go to the site"); ImGui::PopID(); }
    if (!host::AtHome()) { ui::Sub("Home"); ImGui::PushID("home"); Visit(w, c.home, "Pack up and go home"); ImGui::PopID(); }
    if (const PlannerApi* plan = host::Planner()) {
        PlanNeed needs[64]; const int n = std::min(64, plan->Needs("", needs, 64)); if (n > 0) ui::Sub("Still needed for what is planned here"); Cents sum = 0;
        for (int i = 0; i < n; i++) { const Cents price = (Cents)std::llround((double)host::Cost(needs[i].item) * needs[i].amount); sum += price; Row(catalog::Title(needs[i].item) + ": " + Count(std::ceil(needs[i].amount * 100) / 100), price ? Dollars(price) : ""); }
        if (sum) Row("Together", Dollars(sum));
    }
}

static void Maps(const Where& w) {
    static char find[48] = ""; economy::Company& c = host::Company(); Closed(true); ui::Field("##find", find, sizeof find, "Search the maps"); std::vector<std::pair<int, int>> order;      // home, then where it has saves, then the rest
    for (size_t i = 0; i < w.rows->size(); i++) { const auto& r = (*w.rows)[i]; if (ui::Has(r.title + " " + r.by, find)) order.push_back({ host::MapId(r.title) == c.home ? 0 : Ours(r).empty() ? 2 : 1, (int)i }); }
    std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [rank, i] : order) {
        const auto& r = (*w.rows)[(size_t)i]; const std::string id = host::MapId(r.title); ImGui::PushID(i); const auto mine = Ours(r);
        if (Fold("map:" + r.title + r.by, r.title, rank == 0 ? "home" : mine.empty() ? r.size : r.saves[(size_t)mine[0]].ago)) {
            if (!r.by.empty()) ui::Dim("By " + r.by);
            if (mine.empty()) { if (Button("Go there", true)) PackFor(id); }
            else {
                if (Button("Continue", true)) Go(w, i, mine[0]); Next(); if (Button("Continue, and take machines along")) PackFor(id); Next(); if (ui::Sure("new" + id, "Start this map over", "Make a new save?")) Go(w, i, -1);
                if (mine.size() > 1) ui::Sub("Earlier saves");
                for (size_t k = 1; k < mine.size(); k++) { const auto& s = r.saves[(size_t)mine[k]]; ImGui::PushID((int)k); if (Button("Load")) Go(w, i, mine[k]); Next(); ImGui::AlignTextToFramePadding(); Note("Last saved: " + s.ago + "    Played: " + s.played); ImGui::PopID(); }
            }
            if (rank && ui::Sure("home" + id, "Make it home", c.Areas().empty() ? "Move there?" : "You lose the areas you marked, and get half their price back. Move?")) { c.MoveHome(id); host::Changed(); }
            ui::Gap();
        }
        ImGui::PopID();
    }
}

// ---- machines
static std::string sending;                                       // the machine one is choosing a map for
static void Machine(const Where& w, const Asset& a, std::string* act, std::string* to) {
    const catalog::Item* i = catalog::Find(a.item); const bool here = w.site && fleet::Stands(a.id); const std::string no = a.id.substr(a.id.rfind(':') + 1);
    if (!Fold("asset:" + a.id, a.name + ", no. " + no, a.hold == Hold::rented ? "hired, " + Dollars(a.rate) + "/h" : Dollars(a.value))) return;
    auto Do = [&](const char* what) { *act = std::string(what) + a.id; }; ui::Photo(a.item, 130);
    if (sending == a.id) {
        const auto maps = fleet::Maps(); if (maps.empty()) Note("You have not been on another map yet. Take a contract on one, or go to one from the start screen.");
        for (const std::string& m : maps) if (Button("To " + host::MapName(m) + (i && m != host::Company().home ? ", " + Dollars(catalog::Freight(*i)) : ""))) { Do("send "); *to = m; }
        if (Button("Leave it here")) sending.clear();
    } else {
        if (here) { if (Button("Send to another map")) sending = a.id; Next(); if (Button("To the depot, without its load")) Do("home "); }
        if (w.site && a.where == economy::Where::depot) { const Cents f = i && !host::AtHome() ? catalog::Freight(*i) : 0; if (Button(f ? "Bring it here for " + Dollars(f) : "Bring it here", true)) Do("bring "); }
        if (a.where != economy::Where::road || here) { if (here || (w.site && a.where == economy::Where::depot)) Next(); if (a.hold == Hold::owned ? ui::Sure("sell" + a.id, "Sell for " + Dollars((Cents)((double)a.value * .6)), "Sure? Sell it") : Button("End the hire")) Do(a.hold == Hold::owned ? "sell " : "back "); }
    }
    if (a.hold == Hold::owned && a.rate) Note("Bought used: repairs cost " + Dollars(a.rate) + " for each hour it is on a map.");
    ui::Gap();
}
static void Fleet(const Where& w) {
    economy::Company& c = host::Company(); std::string act, to, why;
    if (w.site) Row("Vehicles on this site", std::to_string(game::Vehicles(w.site)) + " of " + std::to_string(fleet::MOST));
    if (c.Fleet().empty()) Note("The company has no machines yet. Buy or hire one from the shops.");
    auto Part = [&](const char* title, auto in) { bool any = false; for (const Asset& a : c.Fleet()) if (in(a)) { if (!any) ui::Sub(title); any = true; ImGui::PushID(a.id.c_str()); Machine(w, a, &act, &to); ImGui::PopID(); } };
    if (w.fit) { if (Button("Fittings and paint")) *w.fit = true; }
    if (w.site) Part("On this map", [](const Asset& a) { return fleet::Stands(a.id); });
    Part("At the depot", [&](const Asset& a) { return a.where == economy::Where::depot && !(w.site && fleet::Stands(a.id)); });
    std::set<std::string> others; for (const Asset& a : c.Fleet()) if (a.where == economy::Where::map && (!w.site || a.map != host::Map())) others.insert(a.map);
    for (const std::string& m : others) Part(host::MapName(m).c_str(), [&](const Asset& a) { return a.where == economy::Where::map && a.map == m; });
    std::set<std::string> roads; for (const Asset& a : c.Fleet()) if (a.where == economy::Where::road && !(w.site && fleet::Stands(a.id))) roads.insert(a.to);
    for (const std::string& m : roads) Part(("On the way to " + host::MapName(m)).c_str(), [&](const Asset& a) { return a.where == economy::Where::road && a.to == m && !(w.site && fleet::Stands(a.id)); });
    if (w.site) if (const auto own = fleet::Theirs(); !own.empty()) { ui::Sub("Belongs to this map"); Note("These came with the map. You can use them here, but not sell them or take them to another map."); for (const auto& [n, k] : own) Row(n, std::to_string(k)); }
    if (act.empty()) return; const std::string what = act.substr(0, act.find(' ')), id = act.substr(act.find(' ') + 1);
    if (what == "bring" && !fleet::Bring(w.site, id, &why)) Say(why);
    if (what == "home") Say(fleet::Home(w.site, id, &why) ? "It is at the depot" : why);
    if (what == "send") { sending.clear(); Say(fleet::Send(w.site, id, to, &why) ? "It is on its way to " + host::MapName(to) : why); }
    if ((what == "sell" || what == "back") && w.site && fleet::Stands(id)) if (const Asset* x = c.Find(id); x && x->where == economy::Where::road) c.Arrive(id, nullptr);      // came just now
    if (what == "sell") { if (w.site && !fleet::Free(w.site, id)) Say("Get out of it first"); else if (c.Sell(id)) host::Changed(); }
    if (what == "back") { if (w.site && !fleet::Free(w.site, id)) Say("Get out of it first"); else if (c.Return(id)) host::Changed(); }
}
static void Headquarters(const Where& w) {
    economy::Company& c = host::Company(); Row("Home map", host::MapName(c.home));
    Note("Mark areas on your home map, wherever you like. What they give you counts on every map.");
    static const struct { const char *kind, *title, *does; } KINDS[] = { { "yard", "Yard", "Building goods get cheaper at 100, 300 and 600 m2" }, { "plant", "Plant", "From 100 m2 on, concrete and asphalt cost about half on your home map" }, { "office", "Office", "One more contract at once for each 30 m2" } };
    int give = -1;
    for (const auto& k : KINDS) {
        if (!strcmp(k.kind, "plant") && !catalog::AnyMix() && c.M2("plant") == 0) continue;      // no mod here sells what it is for
        ui::Sub(k.title); Note(k.does); char now[64];
        if (!strcmp(k.kind, "yard")) snprintf(now, sizeof now, "%.0f %% off", (1 - c.GoodsPart()) * 100); else if (!strcmp(k.kind, "plant")) snprintf(now, sizeof now, "%.0f %% off", (1 - c.MixPart()) * 100); else snprintf(now, sizeof now, "%d of %d contracts", c.Working(), c.Jobs());
        Row("Now " + Count(std::round(c.M2(k.kind))) + " m2", now); ImGui::PushID(k.kind);
        for (size_t i = 0; i < c.Areas().size(); i++) if (const Area& a = c.Areas()[i]; a.kind == k.kind) { ImGui::PushID((int)i); Note(Count(std::round(a.w * 10) / 10) + " x " + Count(std::round(a.l * 10) / 10) + " m"); Next(); if (ui::Sure("area" + std::to_string(i), "Give it up", "For " + Dollars(a.paid / 2) + " back?")) give = (int)i; ImGui::PopID(); }
        if (w.site && host::AtHome() && Button("Mark one, " + Dollars(economy::Company::AreaPrice(k.kind, 1)) + " a m2")) { hq::Start(k.kind); screen::Close(); }
        ImGui::PopID();
    }
    if (give >= 0 && c.RemoveArea((size_t)give)) host::Changed();
    if (w.rows) { ui::Gap(); Note("Areas are marked when you are on the map. You can choose another home map under Maps."); }
    else if (!host::AtHome()) { ui::Gap(); Note("This is not your home map."); if (ui::Sure("move", "Move home to this map", c.Areas().empty() ? "Move here?" : "You lose the areas you marked, and get half their price back. Move?")) { c.MoveHome(host::Map()); host::Changed(); } }
}
static void Books(const Where&) {
    const auto& l = host::Company().Ledger();
    for (size_t i = l.size(); i-- > 0;) Row(l[i].why + (l[i].map.empty() ? "" : ", " + host::MapName(l[i].map)), (l[i].amount > 0 ? "+" : "") + Dollars(l[i].amount), l[i].amount < 0 ? paper::kRed : paper::kInk);
}
static void Messages() {
    static std::set<size_t> fresh; static double seen = -10; Company& c = host::Company(); const auto& all = c.Messages();
    if (ImGui::GetTime() - seen > 1) fresh.clear();               // what was new when the page was opened stays marked while it is open
    seen = ImGui::GetTime(); if (fresh.empty() || c.Unread()) for (size_t i = 0; i < all.size(); i++) if (!all[i].read) fresh.insert(i);
    if (c.Unread()) { c.ReadAll(); host::Changed(); }
    if (all.empty()) { Note("Nothing yet. What the company tells you while you work is kept here."); return; }
    for (size_t i = all.size(); i-- > 0;) {
        const auto& m = all[i]; ImGui::PushID((int)i);
        Note((fresh.count(i) ? "New.  " : "") + m.text, fresh.count(i) ? paper::kInk : ui::look.muted);
        const double in_day = std::fmod(m.hour, DAY);
        Row(std::string(m.from.empty() ? "" : m.from + ", ") + "day " + Count(std::floor(m.hour / DAY) + 1) + ", after " + Hours(in_day) + " of work", m.map.empty() ? "" : host::MapName(m.map), paper::kInk);
        ui::Gap(); ImGui::PopID();
    }
    if (ui::Sure("clear", "Clear the list", "Sure? Clear it")) { c.ClearMessages(); fresh.clear(); host::Changed(); }
}
// ---- the office: the company's own site
const std::vector<std::pair<std::string, std::string>>& Office(bool start) { static const std::vector<std::pair<std::string, std::string>> A = { { "", "Overview" }, { "maps", "Maps" }, { "fleet", "Fleet" }, { "hq", "Headquarters" }, { "books", "Books" }, { "messages", "Notifications" }, { "help", "Help" } }, B = { A[0], A[2], A[3], A[4], A[5], A[6] }; return start ? A : B; }
void Office(const Where& w, const std::string& path) {
    if (path == "maps" && w.rows) Maps(w); else if (path == "fleet") Fleet(w); else if (path == "pack" && !pack.to.empty() && !(w.site && pack.to == host::Map())) Packing(w); else if (path == "leave" && w.site) Leave(w); else if (path == "hq") Headquarters(w); else if (path == "books") Books(w); else if (path == "messages") Messages(); else if (path == "cart") sites::Cart(w); else if (path == "help") help::Page(); else Overview(w);
}
}

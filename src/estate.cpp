#include "estate.h"
#include "browser.h"
#include "company/land.h"
#include "game/game.h"
#include "host.h"
#include "ui.h"
#include <algorithm>
#include <cmath>

namespace estate {
using namespace economy; using pages::Where; using ui::Button; using ui::Count; using ui::Dim; using ui::Hours; using ui::Note; using ui::Row;
static const char* const ADDRESS = "fenceandfield.dirt"; static const char* const TITLE = "Fence & Field";

// ---- while a map is open
static uintptr_t at = 0; static unsigned ticks = 0; static double last = 0; static std::map<std::string, Part> told;      // told: what other mods say of this map. Kept also while it is not the company's, for one may buy it now
void Site(uintptr_t site) { at = site; ticks = 0; last = host::Company().hour; told.clear(); }
int Worth(uintptr_t site, const char* mod, double dollars, const char* includes) {
    if (!site || site != at || host::Map().empty() || !mod || !*mod || !std::isfinite(dollars)) return 0;
    Part p{ "mod", mod, includes ? includes : "", dollars }; std::replace(p.covers.begin(), p.covers.end(), ',', ' '); told[p.id] = p; return 1;
}
void Tick(uintptr_t site) {
    Company& c = host::Company(); if (++ticks % 60 || site != at || !c.Founded() || !host::Usable(nullptr) || host::Map().empty()) return; bool news = false;
    if (Holding* l = c.estate.Get(host::Map()); l && l->Mine()) {
        if (double e[4]; l->m2 <= 0) { for (const host::Place& p : host::Places()) if (p.title == host::MapTitle() && host::Is(p, l->map)) l->m2 = M2Of(p.size); if (l->m2 <= 0 && game::Extents(site, e)) l->m2 = std::max(0., (e[2] - e[0]) * (e[3] - e[1])); news |= l->m2 > 0; }
        for (const auto& [metric, have] : host::Counted()) if (host::Web().Each(metric) > 0) { news |= c.estate.Stood(l->map, metric, have); news |= c.estate.Stands(l->map, { "count", metric, "", have }); } for (const auto& [mod, p] : told) news |= c.estate.Stands(l->map, p);
    }
    for (const Holding& l : c.estate.all) if (l.ForSale()) for (const Bidder& b : Bidders(c, host::Web(), l.map, c.hour)) if (b.from > last) { host::Tell(b.name + " offers " + Dollars(b.price) + " for " + host::MapName(l.map) + ". It is on " + TITLE + ", under Your land", TITLE); news = true; }
    last = c.hour; if (news) host::Changed();
}

// ---- the list: what is installed, as the start screen has it
struct Lot { std::string key, id, title, by; double m2 = 0; };      // key: by which the company has it. id: as the rest of Economy calls that map
static std::vector<Lot> Lots() {
    std::vector<Lot> v; const Company& c = host::Company();
    for (const host::Place& p : host::Places()) {
        const bool alone = std::count_if(host::Places().begin(), host::Places().end(), [&](const host::Place& o) { return o.title == p.title; }) < 2; Lot l; l.id = host::MapId(p.title); l.key = LandKey(l.id, host::Guess(p.title), p.workshop, alone, c); l.title = p.title; l.m2 = M2Of(p.size);
        l.by = p.by.rfind("by ", 0) == 0 || p.by.rfind("By ", 0) == 0 ? p.by.substr(3) : p.by; if (std::none_of(v.begin(), v.end(), [&](const Lot& o) { return o.key == l.key; })) v.push_back(l);
    }
    for (const Holding& l : c.estate.all) if (l.Mine() && std::none_of(v.begin(), v.end(), [&](const Lot& o) { return o.key == l.map; })) v.push_back({ l.map, l.map, host::MapName(l.map), "", 0 }); return v;      // its mod is out, or nobody has been on the start screen
}
static bool Installed(const std::string& key) { const auto& all = host::Places(); return all.empty() || std::any_of(all.begin(), all.end(), [&](const host::Place& p) { return host::Is(p, key) || SameLand(host::MapId(p.title), key); }); }
static double Size(const Company& c, const Lot& l) { const Holding* o = c.estate.Find(l.key); return o && o->m2 > 0 ? o->m2 : l.m2; }
static std::string Tons(double t) { const double step = t < 1000 ? 10 : t < 100000 ? 100 : 1000; std::string s = Dollars((Cents)(std::round(t / step) * step) * 100); return "about " + s.substr(1) + " t"; }
static std::string Big(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 32); return s; }
static std::string Day(double hour) { return "day " + Count(std::floor(hour / DAY) + 1); }
static std::string Short(const Company& c, const Lot& l) {        // size and ground, in one line
    std::string s = l.by.empty() ? "" : "by " + l.by + ", "; const double m2 = Size(c, l); s += m2 > 0 ? SizeText(m2) : "size not known"; const auto all = InGround(c, l.key); if (all.empty()) return s + ", nobody has looked at the ground yet";
    std::string ore; for (const Lode& o : all) if (o.prized) ore += (ore.empty() ? "" : " and ") + o.name; return s + ", " + (ore.empty() ? "nothing valuable found" : ore);
}
static std::string Way(const Company& c, const std::string& map) { const int t = LandTrend(c, map); return t > 0 ? "going up" : t < 0 ? "going down" : "steady"; }
std::vector<std::pair<std::string, std::string>> Parts() {
    int n = 0; for (const Holding& l : host::Company().estate.all) n += l.Mine(); return { { "", "For sale" }, { "yours", "Your land" + (n ? " (" + std::to_string(n) + ")" : "") } };
}
static std::string Offers(size_t n) { return !n ? "for sale, no offer now" : n == 1 ? "for sale, 1 offer" : "for sale, " + std::to_string(n) + " offers"; }
static void List(bool mine) {
    static char find[48] = ""; const Company& c = host::Company(); const auto all = Lots(); std::vector<std::pair<int, const Lot*>> show; for (const Lot& l : all) if (c.estate.Owns(l.key) == mine && (mine || ui::Has(l.title + " " + l.by, find))) show.push_back({ c.maps.count(l.key) ? 0 : 1, &l });      // where one has been comes first
    std::stable_sort(show.begin(), show.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    Note(mine ? "Land that is yours. What you build on it raises what you get for it." : "We sell whole maps. A map you buy is yours to build on and to dig. You can go to the others and work there without buying them, as always."); if (!mine) ui::Field("##find", find, sizeof find, "Search the land"); ui::Gap(2);
    if (ImGui::BeginChild("##land")) {
        for (const auto& [been, l] : show) {
            const economy::Worth v = ValueOf(c, host::Web(), l->key, l->m2, c.hour); const Holding* o = c.estate.Find(l->key); const std::string under = !mine ? "prices here are " + Way(c, l->key) : c.home == l->key ? "home" : o && o->ForSale() ? Offers(Bidders(c, host::Web(), l->key, c.hour).size()) : "";
            ImGui::PushID(l->key.c_str()); if (ui::Ware("##l", "", ui::FIELD, l->title, Short(c, *l), (mine ? "worth " : "") + Dollars(v.all), under, false)) browser::Go(std::string(ADDRESS) + "/map/" + l->key); ImGui::PopID();
        }
        if (show.empty()) Note(mine ? "The company has no land." : host::Places().empty() ? "Which maps are installed is known once you have been on the start screen." : *find ? "Nothing found." : "Every map that is installed is yours.");
    }
    ImGui::EndChild();
}

// ---- the page of one
static void Buy(const Lot& l, const economy::Worth& v) {
    Company& c = host::Company(); std::string why; const auto Done = [&] { host::Changed(); pages::Say(l.title + " is yours now"); };
    if (v.all <= c.Money()) { if (ui::Sure("buy" + l.key, "Buy it for " + Dollars(v.all), "Sure? Pay " + Dollars(v.all))) { if (BuyLand(c, host::Web(), l.key, l.m2, &why)) Done(); else pages::Say(why); } return; }
    const Cents need = (v.all - c.Money() + 99999) / 100000 * 100000; Note("You are " + Dollars(v.all - c.Money()) + " short.", paper::kRed); bool any = false;
    if (c.Loans().size() < 5) for (const economy::Bank& b : host::Web().banks) if (c.Credit(b) >= need) {
        if (!any) ui::Sub("With a loan"); any = true; ImGui::PushID(b.id.c_str()); Row(b.name + ", a day for " + std::to_string(b.longest) + " days", Dollars(Company::Payment(need, c.Rate(b), b.longest)));
        if (ui::Sure("loan" + b.id + l.key, "Borrow " + Dollars(need) + " and buy it", "Sure? Borrow and buy")) { ImGui::PopID(); if (c.Borrow(need, b.longest, &why, b) && BuyLand(c, host::Web(), l.key, l.m2, &why)) Done(); else { host::Changed(); pages::Say(why); } return; } ImGui::PopID();
    }
    if (!any) Note("No bank lends you that much now. Machines you own, savings and a better reputation raise what they lend."); if (Button("Compare the banks")) { std::string to = "diggle.dirt"; for (const economy::Site& s : host::Web().sites) if (s.kind == "finance") to = s.address; browser::Go(to); }
}
static void Sell(const Where& w, const Lot& l) {
    Company& c = host::Company(); const Holding& o = *c.estate.Find(l.key); const std::string keeps = Keeps(c, l.key); std::string why;
    if (SameLand(c.home, l.key)) { Note(keeps, paper::kInk); Note(w.rows ? "You do that under Maps: open the other map there and press \"Make it home\"." : "You do that on the other map: open your company's window there, and press \"Move home to this map\" under Headquarters."); if (Button(w.rows ? "Your maps" : "Headquarters")) browser::Go(w.rows ? "office/maps" : "office/hq"); return; }
    if (!o.ForSale()) { Note("Put it up for sale, and offers come in while you work. You take one, or wait for a better one. Your saves of this map stay as they are, and if you ever buy it back you find all as you left it."); if (Button("Put it up for sale", true)) { if (Offer(c, l.key, &why)) { host::Changed(); pages::Say(l.title + " is up for sale"); } else pages::Say(why); } return; }
    const auto all = Bidders(c, host::Web(), l.key, c.hour); ui::Tag("Up for sale"); Note(all.empty() ? "No offer stands now. They come in every few hours of work, on any map." : "Take one, or wait for a better one. New ones come in as you work."); if (!keeps.empty()) Note(keeps, paper::kRed);
    for (const Bidder& b : all) {
        ImGui::PushID(b.no); ui::Rule(); Row(b.name, Dollars(b.price)); Dim("The offer stands for " + Hours(b.until - c.hour));
        const bool take = keeps.empty() && ui::Sure("take" + l.key + std::to_string(b.no), "Take it", "Sure? Sell it for " + Dollars(b.price)); ImGui::PopID(); if (!take) continue;
        if (SellLand(c, host::Web(), l.key, b.no, &why)) { host::Changed(); pages::Say("Sold to " + b.name + " for " + Dollars(b.price)); } else pages::Say(why); return;
    }
    ui::Gap(4); if (Button("Take it off the market")) { TakeOff(c, l.key); host::Changed(); }
}
static void One(const Where& w, const std::string& path) {
    const Company& c = host::Company(); const auto all = Lots(); const Lot* l = nullptr; for (const Lot& o : all) if (_stricmp(o.key.c_str(), path.c_str()) == 0) l = &o; if (!l) { Note("That map is not installed."); return; }      // an address has no capitals
    const float gap = 14 * paper::S(), half = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2); const bool mine = c.estate.Owns(l->key), here = l->key == host::Map(); const Holding* o = c.estate.Find(l->key); const economy::Worth v = ValueOf(c, host::Web(), l->key, l->m2, c.hour); const double m2 = Size(c, *l);
    ImGui::BeginGroup(); {
        ui::Card card("##about", half); ui::Text(ui::Head(), paper::kTitle, l->title); if (!l->by.empty()) Dim("By " + l->by); Row("Size", m2 > 0 ? SizeText(m2) : "not known"); if (here) Row("You are on it now", ""); if (!Installed(l->key)) Note("This map is not installed now. It stays yours.", paper::kRed);
        ui::Sub("In the ground"); const auto ground = InGround(c, l->key); std::string rest; bool any = false; for (const Lode& k : ground) if (k.prized) { any = true; Row(Big(k.name), Tons(k.tons)); } else rest += (rest.empty() ? "" : ", ") + k.name;
        if (ground.empty()) Note("Nobody has looked yet. Go there, and after a moment you know what it has. Ore in the ground raises the price."); else if (!any) Note("Nothing valuable was found."); if (!rest.empty()) Note((any ? "Also " : "There is ") + rest + ".");
        if (!here && Installed(l->key)) { ui::Gap(); pages::Visit(w, l->id, mine ? "Go there" : "Go and look at it"); if (!mine) Note("You need not buy it for that, or for a contract there."); }
    } ImGui::EndGroup(); ImGui::SameLine(0, gap); ImGui::BeginGroup(); {
        { ui::Card card("##worth", half); ui::Text(ui::Head(), paper::kSection, mine ? "What it is worth" : "The price"); Row("The land", Dollars(v.size)); if (v.ground) Row("What is in the ground", Dollars(v.ground)); if (v.built || mine) Row(mine ? "What you built on it" : "What is built on it", Dollars(v.built)); ui::Rule(); Row("Together", Dollars(v.all)); Dim("Land prices here are " + Way(c, l->key));
          if (mine && !here) Note("What is built is counted while the map is open. This is as you left it."); }
        ui::Gap(2); ui::Card card("##deal", half);
        if (mine) { ui::Text(ui::Head(), paper::kSection, "Yours"); if (o->how == "founded") Row("Yours since the company began", ""); else Row("Bought on " + Day(o->at), "for " + Dollars(o->paid)); Sell(w, *l); }
        else { ui::Text(ui::Head(), paper::kSection, "Buy it"); if (o) Row("You sold it on " + Day(o->left), "for " + Dollars(o->got)); if (SameLand(c.home, l->key)) Note("Your headquarters is here, but the land is not yours."); Row("The company has", Dollars(c.Money()), c.Money() < 0 ? paper::kRed : paper::kInk); Buy(*l, v); }
    } ImGui::EndGroup();
}
void Page(const Where& w, const std::string& path) { if (path.rfind("map/", 0) != 0) { List(path == "yours"); return; } if (ImGui::BeginChild("##one")) One(w, path.substr(4)); ImGui::EndChild(); }
}

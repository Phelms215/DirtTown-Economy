#include "sites.h"
#include "api.h"
#include "browser.h"
#include "estate.h"
#include "catalog.h"
#include "fleet.h"
#include "company/cart.h"
#include "company/heap.h"
#include "game/game.h"
#include "host.h"
#include "loose.h"
#include "screen.h"
#include "sell.h"
#include <algorithm>
#include <cmath>

namespace sites {
using namespace economy; using Where = pages::Where; using ui::Button; using ui::Named; using ui::Reached; using ui::Asked; using ui::Plain; using ui::Count; using ui::Dim; using ui::Hours; using ui::Note; using ui::Row;
static const char* const SORTS[] = { "vehicle", "trailer", "attachment", "piece" };
static Ware WareOf(const catalog::Item& i) { return { i.id, i.title, SORTS[(int)i.sort], i.price }; }
static std::string Percent(double p) { char b[32]; snprintf(b, sizeof b, "%.2f %%", p * 100); return b; }

static ImU32 Hex(const std::string& t, ImU32 other) { if (t.size() != 7 || t[0] != '#') return other; const unsigned long v = strtoul(t.c_str() + 1, nullptr, 16); return IM_COL32((v >> 16) & 255, (v >> 8) & 255, v & 255, 255); }

// ---- shops
static const std::vector<const catalog::Item*>& Stock(const Site& s) {       // by department, then by name; made again when the catalog or the sites change
    static std::map<std::string, std::vector<const catalog::Item*>> all; static int was = -1; if (was != catalog::made) { all.clear(); was = catalog::made; }
    if (const auto k = all.find(s.address); k != all.end()) return k->second;
    auto& list = all[s.address]; for (const auto& i : catalog::All()) if (i.sold && host::Web().Sells(s, WareOf(i))) list.push_back(&i);
    std::sort(list.begin(), list.end(), [](const auto* a, const auto* b) { const auto& cs = host::Web().categories; const Category *x = host::Web().Of(WareOf(*a)), *y = host::Web().Of(WareOf(*b)); const size_t i = x ? (size_t)(x - cs.data()) : 999, j = y ? (size_t)(y - cs.data()) : 999; return i != j ? i < j : _stricmp(a->title.c_str(), b->title.c_str()) < 0; }); return list;
}
bool Open(const Site& s) { return (s.kind != "shop" && s.kind != "rental") || !Stock(s).empty(); }
static void About(const catalog::Item& i) { if (!i.about.empty()) Note(i.about, paper::kInk); if (!i.needs.empty()) Note("You also need: " + i.needs); }
static char find[64] = "";
void Clear() { find[0] = 0; }
static std::string opened;                                        // the one whose buttons show
static bool Line(const catalog::Item& i, const std::string& id, const std::string& small, const std::string& right, const std::string& under) { ImGui::PushID(id.c_str()); if (ui::Ware("##w", i.id, (int)i.sort, i.title, small, right, under, opened == id)) { opened = opened == id ? "" : id; ui::Unsure(); } ImGui::PopID(); return opened == id; }
// ---- the shopping cart: of the company we are in, until the game is closed
static economy::Cart& Basket() { static economy::Cart cart; static std::string of; if (of != host::Slug()) { of = host::Slug(); cart = {}; } return cart; }
int Carted() { return Basket().Count(); }
static std::string Weight(double kg) { return kg < 1000 ? Count(std::round(kg)) + " kg" : Count(std::round(kg / 100) / 10) + " t"; }
static std::string Things(int n) { return std::to_string(n) + (n == 1 ? " thing" : " things"); }
static void Amount(int* n, int least) {                            // - 3 +
    if (Button("-")) *n = std::max(least, *n - 1); pages::Next(); if (Button("+")) *n = std::min(economy::Cart::MOST, *n + 1); pages::Next(); if (Button("+ 5")) *n = std::min(economy::Cart::MOST, *n + 5);
}
static void ToCart(const catalog::Item& i) {
    static std::string of; static int n = 1; if (of != i.id) { of = i.id; n = 1; } economy::Cart& cart = Basket(); const int in = cart.Of(i.id);
    Row("How many", std::to_string(n) + (n > 1 ? ", " + Dollars(host::Cost(i.id) * n) : "")); Amount(&n, 1); pages::Next();
    if (Button("Add to cart", true)) { const int got = cart.Add(i.id, n); pages::Say(!got ? "The cart is full: it holds " + std::to_string(economy::Cart::MOST) + " things" : std::to_string(got) + " x " + i.title + (cart.Of(i.id) > got ? " more" : "") + " in the cart. It is up next to the bell"); n = 1; }
    if (in) Dim("In the cart: " + std::to_string(in)); ui::Gap(2);
}
void Cart(const Where& w) {
    economy::Cart& cart = Basket(); std::vector<fleet::Want> all; for (const auto& l : std::vector<economy::Cart::Line>(cart.lines)) if (const catalog::Item* i = catalog::Find(l.item); i && i->sold) all.push_back({ i, l.n }); else cart.Set(l.item, 0);      // its mod is gone
    if (all.empty()) { Note("Your cart is empty. Open a shop and press \"Add to cart\" on what you need. All of it is ordered together."); ui::Gap(); if (Button("To the shops", true)) browser::Go("diggle.dirt"); return; }
    for (const fleet::Want& l : all) {
        const catalog::Item& i = *l.item; ImGui::PushID(i.id.c_str()); const Cents each = host::Cost(i.id); ui::Ware("##w", i.id, (int)i.sort, i.title, Dollars(each) + " each" + (i.kg > 0 ? ", " + Weight(i.kg) : ""), Dollars(each * l.n), std::to_string(l.n) + " x", false);
        int n = l.n; Amount(&n, 0); pages::Next(); if (Button("Take it out")) n = 0; if (n != l.n) { cart.Set(i.id, n); ui::Unsure(); } ui::Gap(4); ImGui::PopID();
    }
    ui::Rule(); const fleet::Sum s = fleet::Add(all); Row(Things(s.things), Dollars(s.goods)); if (w.site && s.freight) Row("Delivery to this map", Dollars(s.freight)); if (s.kg > 0) Row("Weight", Weight(s.kg));
    Row("Together", Dollars(s.goods + (w.site ? s.freight : 0)), s.goods + (w.site ? s.freight : 0) > host::Company().Money() ? paper::kRed : paper::kInk); ui::Gap(); bool go = false, bring = false;
    if (w.site) { if (const std::string no = fleet::Refuse(w.site, all, true); !no.empty()) Note("Not to this map: " + no + ".", paper::kRed); else { if (Button("Order all of it, bring it here", true)) go = bring = true; pages::Next(); } } else if (s.pieces) Note("You can order goods when you are on the map where you need them.");
    if (!s.pieces) { if (const std::string no = fleet::Refuse(w.site, all, false); !no.empty()) { if (!w.site) Note("You cannot have it now: " + no + ".", paper::kRed); } else if (Button("Order all of it, to the depot", !w.site)) go = true; pages::Next(); }
    if (ui::Sure("empty", "Empty the cart", "Sure? Empty it")) { cart = {}; return; }
    ui::Gap(); if (w.site) Note(!api::Carried() ? "All of it is set down near you, one thing after the other." : "All of it comes on one truck. Machines that can drive in come by themselves.");
    if (!go) return; std::string why; int n = fleet::Order(w.site, all, bring, &why), left = n; pages::Say(why.empty() ? Things(n) + (bring ? n == 1 ? " is on its way" : " are on their way" : n == 1 ? " waits at the depot" : " wait at the depot") : (n ? Things(n) + " went through, then: " : "") + why);
    for (const fleet::Want& l : all) { const int k = std::min(left, l.n); left -= k; cart.Set(l.item->id, l.n - k); }      // what did not go through stays in
}

struct Order { const catalog::Item* item = nullptr; bool hire = false, bring = false; fleet::Deal deal; };
static void Buttons(const Where& w, const catalog::Item& i, bool hire, const fleet::Deal& deal, Order* o) {
    const Cents freight = w.site && !host::AtHome() ? catalog::Freight(i) : 0; if (freight) Row("Delivery to this map", Dollars(freight));
    if (!hire && deal.price < 0) ToCart(i);
    const std::string word = hire ? "Hire it" : i.sort == catalog::Sort::piece ? "Order" : "Buy it";
    if (const std::string no = fleet::Refuse(w.site, i, hire, false, deal); !no.empty()) { Note("You cannot have it now: " + no + ".", paper::kRed); return; }
    if (i.sort == catalog::Sort::piece) { if (!w.site) Note("You can order it when you are on the map where you need it."); else if (Button("Order one now, bring it here")) *o = { &i, false, true, deal }; return; }
    if (w.site) { if (const std::string far_ = fleet::Refuse(w.site, i, hire, true, deal); !far_.empty()) Note("Not to this map: " + far_ + ".", paper::kRed); else { if (Button(word + ", bring it here", hire || deal.price >= 0)) *o = { &i, hire, true, deal }; pages::Next(); } }
    if (Button(word + ", to the depot", !w.site)) *o = { &i, hire, false, deal };
}
static void Place(const Where& w, const Order& o) {
    if (!o.item) return; const std::string t = o.item->title; std::string why; const bool ok = fleet::Order(w.site, *o.item, o.hire, o.bring, &why, o.deal); if (ok) opened.clear();
    pages::Say(ok ? t + (o.bring ? " is on its way" : " waits at the depot") : why);
}
static void Shop(const Where& w, const Site& s, const std::string& path) {
    const float k = paper::S(); const bool hire = s.kind == "rental"; Order order; const auto& stock = Stock(s); std::map<std::string, int> n; std::vector<const Category*> in(stock.size());
    static std::vector<const Category*> cats; static int was = -1; static std::string of; if (was != catalog::made || of != s.address || cats.size() != stock.size()) { was = catalog::made; of = s.address; cats.clear(); for (const auto* i : stock) cats.push_back(host::Web().Of(WareOf(*i))); }
    for (const Category* c : cats) if (c) n[c->id]++;
    if (ImGui::BeginChild("##kinds", ImVec2(212 * k, 0))) {
        auto One = [&](const std::string& id, const std::string& t, int many) { if (!many) return; ImGui::PushID(id.c_str()); if (ui::Pick("##c", t, std::to_string(many), path == id)) browser::Go(s.address + (id.empty() ? "" : "/" + id)); ImGui::PopID(); };
        ui::Sub("Departments"); One("", "All", (int)stock.size()); for (const Category& c : host::Web().categories) One(c.id, c.title, n[c.id]);
    }
    ImGui::EndChild(); ImGui::SameLine(0, 18 * k);
    if (ImGui::BeginChild("##goods")) {
        ui::Field("##find", find, sizeof find, "Search this shop"); ui::Gap(2); bool any = false;
        if (hire) Note("You pay for each hour you work on the map it stands on. You need a day's hire in hand to start."); 
        for (size_t x = 0; x < stock.size(); x++) {
            const catalog::Item& i = *stock[x]; if ((!path.empty() && (!cats[x] || cats[x]->id != path)) || !ui::Has(i.title + " " + i.mod + ", " + i.find, find)) continue; any = true;
            const Cents price = hire ? catalog::Hire(i) : host::Cost(i.id); const std::string small = i.kg > 0 ? (i.kg < 1000 ? Count(std::round(i.kg)) + " kg" : Count(std::round(i.kg / 100) / 10) + " t") : cats[x] ? cats[x]->title : "";
            if (Line(i, i.id, small, Dollars(price) + (hire ? " /h" : ""), i.guessed ? "estimated price" : "")) {
                ui::Card c("##open"); ui::Photo(i.id, 200); About(i); if (!i.mod.empty()) Row("From the mod", i.mod); if (hire) Row("A day of 8 hours", Dollars(price * 8)); else if (i.sort != catalog::Sort::piece) Row("To hire instead, by the hour", Dollars(catalog::Hire(i)));
                if (i.guessed) Dim("The mod it comes from gives no price. This one is guessed from its weight."); ImGui::PushID(i.id.c_str()); Buttons(w, i, hire, {}, &order); ImGui::PopID();
            }
        }
        if (!any) Note(stock.empty() ? "Nothing in stock. What this shop sells comes with another mod." : "Nothing found.");
    }
    ImGui::EndChild(); Place(w, order);
}
static void UsedLot(const Where& w, const Site&) {
    const economy::Company& c = host::Company(); std::vector<Ware> all; for (const auto& i : catalog::All()) if (i.sold) all.push_back(WareOf(i)); const int day = (int)(c.hour / DAY); Order order;
    Note("Used machines cost less, but you pay for repairs for each hour they stand on a map you work on. Other machines come in every two days of work."); ui::Gap(2);
    if (ImGui::BeginChild("##lot")) for (const Used& u : host::Web().Yard(all, host::Slug(), day)) {
        const catalog::Item* i = catalog::Find(u.item); if (!i) continue; const bool sold = c.Did(u.id); const char* state = u.part > .72 ? "good order" : u.part > .6 ? "worn" : "well worn";
        if (Line(*i, u.id, sold ? "sold" : std::string(state) + ", new " + Dollars(i->price), sold ? "SOLD" : Dollars(u.price), sold ? "" : "+ " + Dollars(u.upkeep) + "/h repairs") && !sold) { ui::Card card("##open"); ui::Photo(i->id, 200); About(*i); ImGui::PushID(u.id.c_str()); Row("Less than a new one", Dollars(i->price - u.price)); fleet::Deal d; d.price = u.price; d.upkeep = u.upkeep; d.once = u.id; Buttons(w, *i, false, d, &order); ImGui::PopID(); }
    }
    ImGui::EndChild(); Place(w, order);
}

// ---- loose material by the m3
static int HeapOf(const Loose& l) { static const char* const LOOKS[] = { "sand", "gravel", "clay", "dirt" }; for (int i = 0; i < 4; i++) if (l.look == LOOKS[i]) return ui::HEAP + i; return ui::HEAP + 3; }
static void Yard(const Where& w) {
    static std::string on; static float slid = -1; const economy::Company& c = host::Company(); bool any = false;
    Note("Say how much, then put up the delivery flag where you want it tipped. More takes longer."); ui::Gap(2);
    if (ImGui::BeginChild("##yard")) for (const Loose& l : host::Web().loose) {
        const int number = w.site ? game::Material(w.site, l.id.c_str()) : -1; if (w.site && number < 0) continue; any = true;
        const double each = loose::Price(w.site, l), kg = game::Weight(w.site, number); ImGui::PushID(l.id.c_str());
        if (ui::Ware("##l", l.id, HeapOf(l), l.title, kg > 0 ? Count(std::round(kg / 100) / 10) + " t in a m3" : "", (w.site ? "" : "from ") + Dollars(std::llround(each * 100)) + " /m3", "", on == l.id)) on = on == l.id ? "" : l.id;
        if (on == l.id) {
            ui::Card card("##open"); if (!l.about.empty()) Note(l.about, paper::kInk); if (slid < 0) slid = .22f; const double raw = loose::LEAST + (loose::MOST - loose::LEAST) * slid * slid, m3 = raw < 20 ? std::round(raw) : std::round(raw / 5) * 5;
            ui::Slide("##much", "Amount", &slid, Count(m3) + " m3"); if (kg > 0) Row("Weight", Count(std::round(m3 * kg / 100) / 10) + " t"); Row("The heap", Count(std::round(HeapRadius(m3) * 20) / 10) + " m wide, " + Count(std::round(HeapHeight(m3) * 10) / 10) + " m high");
            const Cents bill = std::llround(each * m3) * 100; Row(w.site ? "Together" : "Together, from", Dollars(bill), bill > c.Money() ? paper::kRed : paper::kInk);
            if (!w.site) Note("You can order it when you are on the map where you need it."); else if (w.station) Note("Open your company's window on foot to order it: you have to stand where it goes."); else if (bill > c.Money()) Note("You cannot have it now: the company is " + Dollars(bill - c.Money()) + " short.", paper::kRed);
            else if (game::CellSize(w.site) <= 0) Note("It cannot be delivered with this version of the game.", paper::kRed); else if (Button("Show where it goes", true)) { loose::Start(l, m3); screen::Close(); }
        }
        ImGui::PopID();
    }
    if (!any) Note("This map has none of what we sell."); ImGui::EndChild();
}

// ---- banks
static Cents Round(double v, Cents step) { return (Cents)std::floor(v / (double)step) * step; }
static void Bank(const Site& s) {
    economy::Company& c = host::Company(); const economy::Bank& b = c.BankOf(s.bank); std::string why; const float k = paper::S(), gap = 14 * k, half = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2); static std::map<std::string, float> at; static std::map<std::string, int> days;
    if (b.id != s.bank) { Note("The mod this bank came with is not installed."); return; }
    if (!s.text.empty()) { ui::Card card("##about"); Note(s.text, paper::kInk); } ui::Gap(2);
    ImGui::BeginGroup(); {
        ui::Card card("##account", half); ui::Text(ui::Head(), paper::kSection, "Your account"); const Account* a = c.AccountAt(b.id);
        if (!a) {
            Row("Interest a day", b.savings > 0 ? Percent(b.savings) : "none"); if (b.opens) Row("To open one", Dollars(b.opens)); if (b.needs > 0) Row("Reputation you need", Count(b.needs), c.reputation < b.needs ? paper::kRed : paper::kInk);
            if (b.saved > 0) Note("They lend more to savers: " + Count(b.saved) + " times what you keep here on average."); if (b.savings <= 0 && b.saved <= 0) Note("This bank only lends.");
            else if (c.reputation < b.needs) Note("You have a reputation of " + Count(c.reputation) + ". Finish a few jobs first."); else if (c.Money() < b.opens) Note("You are " + Dollars(b.opens - c.Money()) + " short.", paper::kRed);
            else if (Button(b.opens ? "Open an account with " + Dollars(b.opens) : "Open an account", true)) { if (c.OpenAccount(b.id, b.opens, &why)) { host::Changed(); pages::Say("You have an account at " + b.name + " now"); } else pages::Say(why); }
        } else {
            ui::Text(paper::fMonoBold, paper::kTitle, Dollars(a->balance)); Row("On average here", Dollars((Cents)a->average)); Row("Open for", std::to_string(a->days) + (a->days == 1 ? " day" : " days")); Row("Interest a day", Percent(b.savings)); ui::Gap(2);
            float& in = at[b.id + "in"]; if (!in) in = .25f; const Cents put = std::max<Cents>(0, in > .995f ? c.Money() : Round((double)c.Money() * in, 10000)); ImGui::PushID("in"); ui::Slide("##in", "Put in", &in, Dollars(put)); if (put > 0) { if (Button("Put it in", true)) { if (c.Deposit(b.id, put)) host::Changed(); } } else Dim("There is nothing to put in"); ImGui::PopID(); ui::Gap(2);
            float& out = at[b.id + "out"]; if (!out) out = .5f; const Cents take = out > .995f ? a->balance : Round((double)a->balance * out, 10000); ImGui::PushID("out"); ui::Slide("##out", "Take out", &out, Dollars(take)); if (take > 0) { if (Button("Take it out")) { if (c.Withdraw(b.id, take)) host::Changed(); } } else Dim("There is nothing to take out"); ImGui::PopID();
            ui::Gap(4); if (ui::Sure("shut" + b.id, "Close the account", "Sure? You get the money back")) { if (c.CloseAccount(b.id)) host::Changed(); else pages::Say("Pay back what you owe them first"); }
        }
    } ImGui::EndGroup(); ImGui::SameLine(0, gap); ImGui::BeginGroup(); {
        std::string pay; Cents sum = 0; {
            ui::Card card("##loans", half); ui::Text(ui::Head(), paper::kSection, "Your loans here"); bool any = false; const std::string first = host::Web().banks.empty() ? "" : host::Web().banks[0].id;
            for (const Loan& l : c.Loans()) {
                const bool lost = c.BankOf(l.bank).id != l.bank || l.bank.empty(); if (l.bank != b.id && !(lost && b.id == first)) continue; any = true;      // the loans of a bank that is gone are paid to the first
                ImGui::PushID(l.id.c_str()); Row("Still owed of " + Dollars(l.first), Dollars(l.owed)); Row("A day, at " + Percent(l.rate), Dollars(std::min(l.payment, l.owed)), l.missed ? paper::kRed : paper::kInk); if (l.missed) Note(std::to_string(l.missed) + " missed. After " + std::to_string(c.BankOf(l.bank).patience) + " they take one of your machines.", paper::kRed);
                const Cents one = std::min(l.payment, l.owed); if (one < l.owed && one <= c.Money()) { if (Button("Pay " + Dollars(one))) pay = l.id, sum = one; pages::Next(); } if (l.owed <= c.Money()) { if (Button("Pay it off")) pay = l.id, sum = l.owed; } else Dim("Not enough to pay it off"); ImGui::PopID(); ui::Rule();
            }
            if (any) Note("A payment is taken after each day of 8 hours worked, next in " + Hours(DAY - std::fmod(c.hour, DAY)) + "."); else Note("You owe them nothing.");
        } ui::Gap(2); {
            ui::Card card("##borrow", half); ui::Text(ui::Head(), paper::kSection, "Borrow"); const Cents credit = c.Credit(b), step = 100000;
            if (credit < step) Note(c.reputation < b.needs ? "They lend to companies with a reputation of " + Count(b.needs) + ". You have " + Count(c.reputation) + "." : b.member && !c.AccountAt(b.id) ? "They lend only to people with an account here. Open one first." : std::any_of(c.Loans().begin(), c.Loans().end(), [&](const Loan& l) { return l.missed && (!b.blind || l.bank == b.id); }) ? "Not now: a payment is late." : "They will not lend you more now. Machines you own, savings here and a better reputation raise the limit.");
            else {
                Row("They lend you up to", Dollars(credit)); float& part = at[b.id + "loan"]; if (!part) part = .5f; const Cents much = std::max(step, Round((double)credit * part, step)); std::vector<int> terms; for (int d : { 10, 20, 30, 60, 90, 120, 240 }) if (d <= b.longest) terms.push_back(d); if (terms.empty()) terms.push_back(b.longest); while (terms.size() > 4) terms.erase(terms.begin());
                std::vector<std::string> names; for (int d : terms) names.push_back(std::to_string(d) + " days"); int& d = days[b.id]; d = std::clamp(d, 0, (int)terms.size() - 1); ui::Slide("##much", "Amount", &part, Dollars(much)); if (const int hit = ui::Choice(names, d, 80); hit >= 0) d = hit;
                const double rate = c.Rate(b); const Cents a = economy::Company::Payment(much, rate, terms[(size_t)d]); Row("Interest a day", Percent(rate)); Row("Payment a day", Dollars(a)); Row("Paid back in all, about", Dollars(a * terms[(size_t)d]));
                if (ui::Sure("loan" + b.id, "Borrow " + Dollars(much), "Sure? Borrow " + Dollars(much))) { if (c.Borrow(much, terms[(size_t)d], &why, b)) { host::Changed(); pages::Say(b.name + " has lent you " + Dollars(much)); } else pages::Say(why); }
            }
        }
        if (!pay.empty()) { if (c.Repay(pay, sum)) host::Changed(); else pages::Say("That did not go through"); }
    } ImGui::EndGroup();
}

// ---- all banks in one
static const Site* SiteOf(const std::string& bank) { for (const Site* s : browser::All()) if (s->kind == "bank" && s->bank == bank) return s; return nullptr; }
static void Finance() {
    const economy::Company& c = host::Company(); const float k = paper::S(), gap = 14 * k, half = std::floor((ImGui::GetContentRegionAvail().x - gap) / 2); Cents saved = 0, daily = 0; for (const Account& a : c.Accounts()) saved += a.balance; for (const Loan& l : c.Loans()) daily += std::min(l.payment, l.owed);
    if (ImGui::BeginChild("##finance")) {
        ImGui::BeginGroup(); { ui::Card card("##mine", half); ui::Text(ui::Head(), paper::kSection, "Your money"); Row("The company has", Dollars(c.Money()), c.Money() < 0 ? paper::kRed : paper::kInk); Row("In accounts", Dollars(saved)); Row("Owed to banks", Dollars(c.Owed()), c.Owed() ? paper::kRed : paper::kInk); ui::Rule(); Row("All together", Dollars(c.Money() + saved - c.Owed())); } ImGui::EndGroup(); ImGui::SameLine(0, gap);
        ImGui::BeginGroup(); { ui::Card card("##due", half); ui::Text(ui::Head(), paper::kSection, "Your loans"); if (c.Loans().empty()) Note("You owe nobody anything."); else {
            for (const Loan& l : c.Loans()) { const economy::Bank& b = c.BankOf(l.bank); const Site* s = SiteOf(b.id); ImGui::PushID(l.id.c_str()); if (ui::Pick("##l", s ? s->title : b.name, Dollars(l.owed) + (l.missed ? ", late" : ""), false, l.missed ? paper::kRed : paper::kInk) && s) browser::Go(s->address); ImGui::PopID(); }
            Row("Payments a day", Dollars(daily)); Note("Next in " + Hours(DAY - std::fmod(c.hour, DAY)) + " of work."); } } ImGui::EndGroup();
        ui::Gap(4); ui::Sub("Banks"); int n = 0; const int cols = std::clamp((int)(ImGui::GetContentRegionAvail().x / (300 * k)), 1, 3); const float wide = std::floor((ImGui::GetContentRegionAvail().x - gap * (float)(cols - 1)) / (float)cols);
        for (const economy::Bank& b : host::Web().banks) {
            const Site* s = SiteOf(b.id); if (!s) continue; if (n++ % cols) ImGui::SameLine(0, gap); const Account* a = c.AccountAt(b.id); const Cents credit = c.Credit(b); ImGui::PushID(b.id.c_str()); ImGui::BeginGroup(); {
            ui::Card card("##bank", wide);
            const ImVec2 p = ImGui::GetCursorScreenPos(); const float r = std::min((float)s->round, 8.f) * k; ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + 6 * k, p.y + 44 * k), Hex(s->head, ui::look.accent), std::min(r, 3 * k)); ImGui::Indent(16 * k);
            ui::Text(ui::Head(), paper::kSection, s->title); Note(s->slogan); ImGui::Unindent(16 * k); ui::Gap(2);
            Row("Savings earn, a day", b.savings > 0 ? Percent(b.savings) : "nothing"); Row("A loan costs you, a day", Percent(c.Rate(b))); Row("They lend you now, up to", credit >= 100000 ? Dollars(credit) : b.member && !a ? "members only" : "nothing"); Row("Longest time to pay back", std::to_string(b.longest) + " days"); if (b.needs > c.reputation) Row("Reputation you need", Count(b.needs), paper::kRed); if (a) Row("In your account", Dollars(a->balance));
            if (Button("Go to " + s->title, true)) browser::Go(s->address); } ImGui::EndGroup(); ImGui::PopID();
        }
        if (!n) Note("There is no bank.");
    }
    ImGui::EndChild();
}

// ---- work
static void Goals(const Contract& k) { for (const Goal& g : k.goals) { if (k.stage == Stage::active) Row((g.Met() ? "+ " : "- ") + Named(g), Reached(g)); else if (const std::string n = Asked(g); !n.empty()) Row(Named(g), n); else Note("- " + Plain(g)); } }
static void Order(const Contract& k) {                            // a client for loads: paid as they come
    const economy::Good* g = host::Company().market.Find(k.wants); Row("For each " + (g ? g->one : std::string("t")), economy::EachText(k.each)); Row("For all of it", Dollars(k.pays)); if (k.got) Row("Paid so far", Dollars(k.got)); Row("Reputation if done in time", "+" + Count(k.reputation));
    if (k.stage == Stage::offered && k.closes > 0) Row("The offer stands for", Hours(std::max(0., k.closes - host::Company().hour))); std::string on; if (g) for (const auto& [map, t] : g->maps) on += (on.empty() ? "" : ", ") + host::MapName(map); if (!on.empty()) Row("It lies on", on);
    Note("Each load is paid when the truck leaves it at the edge of a map. The hours count wherever you work.");
}
static void Bids(const Where& w, const std::string& path) {
    economy::Company& c = host::Company(); std::string accept, finish, quit, bid, why; Cents price = 0; static std::map<std::string, float> at; int shown = 0; auto In = [&](Stage s) { return path == "offers" ? s == Stage::offered : path == "underway" ? s == Stage::active : path == "done" ? s == Stage::done || s == Stage::failed || s == Stage::lost : s == Stage::tender; };
    if (path.empty()) Note("Name your price. The client compares the prices and the reputation of all who bid."); if (path == "underway" || path == "offers") Note(std::to_string(c.Working()) + " of " + std::to_string(c.Jobs()) + " contracts under way. A larger office at your headquarters lets you take more.");
    std::vector<const Contract*> all; for (const Contract& k : c.Contracts()) if (In(k.stage)) all.push_back(&k); if (path == "done") std::reverse(all.begin(), all.end()); std::stable_sort(all.begin(), all.end(), [](const Contract* a, const Contract* b) { return (a->map == host::Map()) > (b->map == host::Map()); }); std::stable_sort(all.begin(), all.end(), [&](const Contract* a, const Contract* b) { return c.Lacks(*a).empty() > c.Lacks(*b).empty(); });      // what cannot be signed without another mod, last
    if (ImGui::BeginChild("##jobs")) for (const Contract* one : all) {
        const Contract& k = *one; shown++; ImGui::PushID(k.id.c_str()); { ui::Card card("##job"); ui::Text(ui::Head(), paper::kSection * 1.1f, k.name); Dim(k.Supply() ? k.client + ", by truck from any map" : k.client + ", at " + host::MapName(k.map) + (k.map == host::Map() ? ", where you are" : ""));
        if (k.stage == Stage::tender || k.stage == Stage::offered || k.stage == Stage::active) {
            if (!k.text.empty()) Note(k.text); Goals(k); if (k.hours > 0) Row("Time", (k.stage == Stage::active ? Hours(k.worked) + " of " : "") + Hours(k.hours) + (k.late ? ", then -" + Dollars(k.late) + "/h" : ""));
        }
        if (k.stage == Stage::tender) {
            Row("What they want to spend, about", Dollars(k.budget)); if (const double m = host::Web().Material(k); m > 0) Row("Material will cost you about", Dollars((Cents)(m * 100))); Row("Reputation if done in time", "+" + Count(k.reputation)); Row("Bids close in", Hours(std::max(0.0, k.closes - c.hour)));
            std::string others; for (const Rival& r : k.rivals) others += (others.empty() ? "" : ", ") + r.name + " (" + Count(r.reputation) + ")"; Note((others.empty() ? "Nobody else has bid." : "Also bidding, with their reputation: " + others + ".") + (k.weight < .35 ? " The lowest price will most likely get it." : k.weight < .55 ? " Price counts most, but reputation helps." : " Reputation counts more than price here."));
            if (c.reputation < k.needs) Dim("You need a reputation of " + Count(k.needs) + ". Yours is " + Count(c.reputation), paper::kRed);
            else if (const std::string no = c.Lacks(k); !no.empty()) Dim("It needs " + no, paper::kRed);
            else {
                float& f = at[k.id]; if (!f) f = k.bid ? (float)std::clamp(((double)k.bid / (double)k.budget - .4) / .7, .01, 1.0) : .7f; const Cents mine = Round((double)k.budget * (.4 + .7 * f), 5000); ui::Slide("##bid", "Your price", &f, Dollars(mine));
                if (k.bid) { ui::Tag("Your bid: " + Dollars(k.bid)); Note("They decide within a quarter of an hour of work, on any map. You can still change it."); if (mine != k.bid && Button("Change it to " + Dollars(mine))) bid = k.id, price = mine; } else if (Button("Send the bid", true)) bid = k.id, price = mine;
            }
        } else if (k.Supply() && (k.stage == Stage::offered || k.stage == Stage::active)) Order(k); else if (k.stage == Stage::offered || k.stage == Stage::active) { if (k.advance) Row("Paid when you sign", Dollars(k.advance)); Row("Paid when it is done", Dollars(k.pays)); }
        if (k.stage == Stage::offered) { if (!k.winner.empty()) Note("You won this job. Sign it when you are ready."); if (c.reputation < k.needs) Dim("You need a reputation of " + Count(k.needs), paper::kRed); else if (const std::string no = c.Lacks(k); !no.empty()) Dim("It needs " + no, paper::kRed); else if (Button("Sign the contract", true)) accept = k.id; }
        if (k.stage == Stage::active) {
            if (const std::string no = c.Lacks(k); !no.empty()) Dim("It needs " + no + ". Without it the work cannot be counted", paper::kRed);
            if (k.Supply()) { if (ui::Sure(k.id, "Give it up", "Sure? What you brought is paid, but it costs you reputation")) quit = k.id; } else if (w.rows || k.map != host::Map()) { pages::Visit(w, k.map, "Go to the site"); pages::Next(); } else if (k.Ready() && Button("Hand it over", true)) finish = k.id;
            if (!k.Supply() && (w.rows || k.map == host::Map()) && !k.Ready() && ui::Sure(k.id, "Give it up", "Sure? You pay back what you got for signing")) quit = k.id;
        }
        if (k.stage == Stage::done && k.Supply()) Dim("All of it delivered, for " + Dollars(k.got)); else if (k.stage == Stage::done) Dim("Done, for " + Dollars(k.pays - k.Off() + k.advance) + (k.Off() ? ". It was late: " + Dollars(k.Off()) + " less" : "")); if (k.stage == Stage::failed) Dim("Given up", paper::kRed); if (k.stage == Stage::lost) Dim(k.winner.empty() ? "Your price was too high: " + Dollars(k.bid) : k.winner + " got it. You asked " + Dollars(k.bid), paper::kRed);
        } ImGui::PopID(); ui::Gap(2);
    }
    const auto& kinds = host::Web().jobs; const bool any_kind = std::any_of(kinds.begin(), kinds.end(), [&](const JobKind& j) { Contract x; x.mods = j.mods; for (const JobGoal& g : j.goals) x.goals.push_back({ g.metric, g.text }); return c.Lacks(x).empty(); });
    if (!shown) Note(path == "offers" ? "Nothing to sign. Win a bid first. Clients who want loads of material come up here as well." : path == "underway" ? "No work under way." : path == "done" ? "Nothing yet." : any_kind ? "No jobs are out for bids now. New ones come in as you work." : "There are no jobs here yet. Jobs come with other mods, such as Power and Concrete & Asphalt. The map's own jobs pay the company too."); ImGui::EndChild();
    if (!accept.empty()) { if (c.Accept(accept, &why)) { host::Changed(); browser::Go("bidboard.dirt/underway"); } else pages::Say(why); }       // only now: these change the list
    if (!finish.empty()) { if (c.Finish(finish, &why)) { host::Changed(); pages::Say("Handed over. You have been paid. Office, Overview: pack up what goes home"); } else pages::Say(why); }
    if (!quit.empty() && c.GiveUp(quit)) host::Changed();
    if (!bid.empty()) { if (c.Bid(bid, price, &why)) { host::Changed(); pages::Say("Your bid is in"); } else pages::Say(why); }
}

std::vector<std::pair<std::string, std::string>> Parts(const Site& s) {
    if (s.kind == "land") return estate::Parts(); if (s.kind == "loose") return { { "", "We sell" }, { "buy", "We buy" } }; if (s.kind != "bids") return {}; int n[6] = {}; for (const Contract& c : host::Company().Contracts()) n[(int)c.stage] += c.stage != Stage::offered || host::Company().Lacks(c).empty();      // those that cannot be signed are listed, not counted
    auto With = [](const char* t, int k) { return k ? std::string(t) + " (" + std::to_string(k) + ")" : std::string(t); };
    return { { "", With("Open for bids", n[(int)Stage::tender]) }, { "offers", With("To sign", n[(int)Stage::offered]) }, { "underway", With("Under way", n[(int)Stage::active]) }, { "done", "Finished" } };
}
void Draw(const Where& w, const Site& s, const std::string& path) {
    if (s.kind == "shop" || s.kind == "rental") Shop(w, s, path); else if (s.kind == "used") UsedLot(w, s); else if (s.kind == "bank") { if (ImGui::BeginChild("##bank")) Bank(s); ImGui::EndChild(); } else if (s.kind == "bids") Bids(w, path); else if (s.kind == "loose") { if (path == "buy") sell::Prices(); else Yard(w); } else if (s.kind == "finance") Finance(); else if (s.kind == "land") estate::Page(w, path); else Note(s.text, paper::kInk);
}

// ---- the first page
static void Todo(const Where& w) {                                // what a new company would do next
    const economy::Company& c = host::Company(); auto Step = [&](const std::string& t, const char* word, const char* to) { ui::Card card("##next"); ui::Text(ui::Head(), paper::kSection, "What next?"); Note(t, paper::kInk); if (word && Button(word, true)) browser::Go(to); };
    std::string money = "diggle.dirt"; for (const Site* s : browser::All()) if (s->kind == "finance") { money = s->address; break; } std::string hire = "diggle.dirt"; for (const Site* s : browser::All()) if (s->kind == "rental") { hire = s->address; break; }
    int offered = 0, asked = 0, open = 0; const Contract* on = nullptr; for (const Contract& k : c.Contracts()) { offered += k.stage == Stage::offered && c.reputation >= k.needs && c.Lacks(k).empty(); asked += k.stage == Stage::tender && k.bid; open += k.stage == Stage::tender && !k.bid && c.reputation >= k.needs && c.Lacks(k).empty(); if (k.stage == Stage::active && (!on || k.map == host::Map())) on = &k; }
    for (const Loan& l : c.Loans()) if (l.missed) { Step("A loan payment is late. Pay it, or the bank takes one of your machines.", "Your loans", money.c_str()); return; }
    if (on && on->Ready()) Step("The work for " + on->client + " is done. Hand it over and get paid.", "Your contracts", "bidboard.dirt/underway");
    else if (on && c.Fleet().empty()) Step("You have work but no machines. Hire what you need by the hour, or buy it.", "Hire machines", hire.c_str());
    else if (on && on->Supply()) Step("Under way: " + on->name + " for " + on->client + ". Load a truck with it and drive slowly to the edge of the map.", "Your contract", "bidboard.dirt/underway");
    else if (on) Step("Under way: " + on->name + " at " + host::MapName(on->map) + (w.rows ? ". Go to that map to work on it." : on->map == host::Map() ? ", the map you are on. The contract says what is still missing." : ". It is on another map: leave this one and go there from the start screen."), "Your contract", "bidboard.dirt/underway");
    else if (offered) Step("There is a contract waiting for your signature.", "Sign it", "bidboard.dirt/offers");
    else if (asked) Step(w.site ? "Your bid is in. They answer within a quarter of an hour of work, about a minute and a half." : "Your bid is in. They answer once you have worked a little: go to a map, your home for one.", w.rows ? "Your maps" : nullptr, "office/maps");
    else if (!open) Step(w.site ? "No client is asking for bids that you could take. The jobs on this map pay your company too." : "No client is asking for bids that you could take. Every map has jobs of its own, and they pay your company too.", w.rows ? "Your maps" : nullptr, "office/maps");
    else Step("Look for work. Clients say what they want and about what they can spend, and you name your price.", "Jobs out for bids", "bidboard.dirt");
}
static void Tile(const Site& s, float tw, float th) {               // a site: its name in its own colors, and what it says of itself
    const float k = paper::S(); ImGui::PushID(s.address.c_str()); const ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + tw, p.y + th); if (ImGui::InvisibleButton("##t", ImVec2(tw, th))) browser::Go(s.address);
    const bool over = ImGui::IsItemHovered(); ImDrawList* dl = ImGui::GetWindowDrawList(); const float r = std::min((float)s.round, 8.f) * k; const ImU32 on = Hex(s.on_head, ui::look.on_head);
    dl->AddRectFilled(p, q, Hex(s.head, ui::look.head), r); if (over) dl->AddRect(p, q, ui::look.accent, r, 0, paper::Px(3)); dl->PushClipRect(p, ImVec2(q.x - 6 * k, q.y), true);
    { paper::Font f(s.font == "typed" ? paper::fMonoBold : s.font == "heavy" ? paper::fBlack : paper::fBold, paper::kSection * 1.1f); dl->AddText(ImVec2(p.x + 12 * k, p.y + 11 * k), on, s.title.c_str()); }
    { paper::Font f(paper::fLabel, paper::kSmall); float y = p.y + 40 * k; for (const std::string& l : ui::Lines(s.slogan, tw - 22 * k)) { dl->AddText(ImVec2(p.x + 12 * k, y), paper::Col(on, .85f), l.c_str()); y += ImGui::GetFontSize(); } } dl->PopClipRect(); ImGui::PopID();
}
static void Logo(float size) {                                    // in the colors of what lies on a job site
    static const struct { const char* c; ImU32 col; } ALL[] = { { "D", IM_COL32(226, 146, 20, 255) }, { "i", IM_COL32(168, 88, 48, 255) }, { "g", IM_COL32(74, 120, 62, 255) }, { "g", IM_COL32(226, 146, 20, 255) }, { "l", IM_COL32(52, 96, 140, 255) }, { "e", IM_COL32(168, 88, 48, 255) } };
    paper::Font f(paper::fBlack, size); float w = 0, h = 0; for (const auto& l : ALL) { const ImVec2 z = ImGui::CalcTextSize(l.c); w += z.x; h = std::max(h, z.y); } const float room = ImGui::GetContentRegionAvail().x; ImVec2 p = ImGui::GetCursorScreenPos(); p.x += std::floor((room - w) / 2);
    for (const auto& l : ALL) { ImGui::GetWindowDrawList()->AddText(p, l.col, l.c); p.x += ImGui::CalcTextSize(l.c).x; } ImGui::Dummy(ImVec2(room, h));
}
void Start(const Where& w, const std::string& search) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x; static char ask[96] = ""; static std::string of; if (of != search) { of = search; snprintf(ask, sizeof ask, "%s", search.c_str()); }
    if (search.empty()) ui::Gap(8); Logo(search.empty() ? 58.f : 34.f); ui::Gap(4);
    const float wide = std::min(full, 560 * k); ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::floor((full - wide) / 2)); bool go; {
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ui::look.panel); ImGui::PushStyleColor(ImGuiCol_Border, paper::Col(ui::look.ink, .25f)); ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 18 * k); ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, paper::Px(1)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(18 * k, 9 * k));
        ImGui::SetNextItemWidth(wide); paper::Font f(paper::fLabel, paper::kLabel); go = ImGui::InputTextWithHint("##ask", "What do you need? A machine, a pole, gravel...", ask, sizeof ask, ImGuiInputTextFlags_EnterReturnsTrue); ui::Keep(ask, sizeof ask); ImGui::PopStyleVar(3); ImGui::PopStyleColor(2); }
    ui::Gap(8); if (go) { browser::Go("diggle.dirt/" + ui::Trim(ask)); return; }
    const float gap = 10 * k; const int cols = std::max(2, (int)(full / (230 * k))); const float tw = std::floor((full - gap * (float)(cols - 1)) / (float)cols), th = std::floor(78 * k);
    auto Tiles = [&](const char* title, auto fits) { int n = 0; for (const Site* s : browser::All()) if (fits(*s)) { if (!n) ui::Sub(title); if (n++ % cols) ImGui::SameLine(0, gap); Tile(*s, tw, th); } if (n) ui::Gap(4); return n; };
    if (!search.empty()) {
        int n = Tiles("Sites", [&](const Site& s) { return ui::Has(s.title + " " + s.slogan + " " + s.address, search.c_str()); }), m = 0; auto Head = [&] { if (!m++) ui::Sub("Goods"); };
        for (const Site& s : host::Web().sites) if (s.kind == "loose") for (const Loose& l : host::Web().loose) if (ui::Has(l.title, search.c_str())) { Head(); if (ui::Ware(("##l" + l.id).c_str(), l.id, HeapOf(l), l.title, s.title, (w.site ? "" : "from ") + Dollars(std::llround(loose::Price(w.site, l) * 100)) + " /m3", "", false)) browser::Go(s.address); }
        for (const auto& i : catalog::All()) if (i.sold && m < 40 && ui::Has(i.title + ", " + i.find, search.c_str())) for (const Site& s : host::Web().sites) if (s.kind == "shop" && host::Web().Sells(s, WareOf(i))) { Head(); if (ui::Ware(("##i" + i.id).c_str(), i.id, (int)i.sort, i.title, s.title, Dollars(host::Cost(i.id)), "", false)) { browser::Go(s.address); snprintf(find, sizeof find, "%s", i.title.c_str()); } break; }
        if (!n && !m) Note("Nothing found for \"" + search + "\"."); return;
    }
    Todo(w); ui::Gap(2); const auto Is = [](const Site& s, std::initializer_list<const char*> kinds) { return std::any_of(kinds.begin(), kinds.end(), [&](const char* q) { return s.kind == q; }); };
    Tiles("Shops and hire", [&](const Site& s) { return Is(s, { "shop", "used", "rental", "loose" }); }); Tiles("Work", [&](const Site& s) { return Is(s, { "bids" }); }); Tiles("Money and land", [&](const Site& s) { return Is(s, { "finance", "land" }); }); Tiles("More", [&](const Site& s) { return Is(s, { "page", "own" }); });
    ui::Sub("Lately"); const auto& l = host::Company().Ledger(); for (size_t i = l.size(), m = 0; i-- > 0 && m < 5; m++) Row(l[i].why, (l[i].amount > 0 ? "+" : "") + Dollars(l[i].amount), l[i].amount < 0 ? paper::kRed : paper::kInk);
}
}

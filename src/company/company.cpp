#include "company.h"
#include "keep.h"
#include "supply.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace economy {
static constexpr size_t KEPT = 400;                                // entries kept in full; of older ones only the id
static constexpr double LIMIT = 9e15;                              // a double counts cents exactly up to here
static Cents Read(double d) { return std::isfinite(d) && std::fabs(d) < LIMIT ? (Cents)std::llround(d) : 0; }

void Company::Found(const std::string& n, const std::string& h, Cents start) {
    Company c; c.banks = std::move(banks); c.mods = std::move(mods); c.counted = std::move(counted); c.heard = heard; c.market.key = market.key; *this = std::move(c);
    name = n; home = h;
    Take("start", start, "Starting money"); estate.Give(home, hour, &ids);
}
void Company::Book(const std::string& id, Cents amount, const std::string& why, const std::string& map) {
    ids.insert(id); money += amount;
    ledger.push_back({ id, why, map, amount, hour });
    if (ledger.size() > KEPT) ledger.erase(ledger.begin(), ledger.end() - KEPT);
}
void Company::Take(const std::string& id, Cents amount, const std::string& why, const std::string& map) {
    if (amount > 0 && !Did(id)) Book(id, amount, why, map);
}
bool Company::Spend(const std::string& id, Cents amount, const std::string& why, const std::string& map) {
    if (Did(id)) return true;
    if (amount < 0 || amount > money) return false;
    Book(id, -amount, why, map);
    return true;
}
Asset* Company::Get(const std::string& id) { for (Asset& a : fleet) if (a.id == id) return &a; return nullptr; }
const Asset* Company::Find(const std::string& id) const { for (const Asset& a : fleet) if (a.id == id) return &a; return nullptr; }
Contract* Company::Job(const std::string& id) { for (Contract& c : contracts) if (c.id == id) return &c; return nullptr; }

bool Company::Held(const std::string& id) const { for (const Section& s : odd.sections) if (s.name == "machine" && !id.empty() && s.table.Text("id") == id) return true; return false; }
std::string Company::NewId(const std::string& item) const {
    int k = 1; std::string id; do id = item + ":" + std::to_string(k++); while (Did("buy:" + id) || Did("rent:" + id) || Find(id) || Held(id)); return id;
}
bool Company::Buy(const std::string& id, const std::string& item, const std::string& n, Cents price, bool parks, Cents upkeep) {
    if (Find(id) || Did("buy:" + id) || !Spend("buy:" + id, price, "Bought " + n)) return false;
    Asset a; a.id = id; a.item = item; a.name = n; a.value = price; a.parks = parks; a.rate = std::max<Cents>(0, upkeep);
    fleet.push_back(a);
    return true;
}
bool Company::Rent(const std::string& id, const std::string& item, const std::string& n, Cents per_hour, Cents deposit, bool parks) {
    if (per_hour < 0 || Find(id) || Did("rent:" + id) || !Spend("rent:" + id, deposit, "Rented " + n)) return false;
    Asset a; a.id = id; a.item = item; a.name = n; a.hold = Hold::rented; a.rate = per_hour; a.parks = parks;
    fleet.push_back(a);
    return true;
}
// A bill comes whether there is money or not: that is the one way into debt.
void Company::Bill(Asset& a, double hours) {
    const Cents c = (Cents)std::llround(hours * (double)a.rate);
    a.hours -= hours;
    if (c > 0) Book("bill:" + std::to_string(++bills), -c, (a.hold == Hold::rented ? "Rent of " : "Repairs to ") + a.name, a.map);
}
bool Company::Return(const std::string& id) {
    Asset* a = Get(id);
    if (!a || a->hold != Hold::rented || a->where == Where::road) return false;
    Bill(*a, a->hours);
    fleet.erase(fleet.begin() + (a - fleet.data()));
    return true;
}
bool Company::Sell(const std::string& id, double part) {
    Asset* a = Get(id);
    if (!a || a->hold != Hold::owned || a->where == Where::road) return false;
    Take("sell:" + id, (Cents)std::llround((double)a->value * std::clamp(part, 0.0, 1.0)), "Sold " + a->name);
    fleet.erase(fleet.begin() + (a - fleet.data()));
    return true;
}
bool Company::Place(const std::string& id, const std::string& map) {
    Asset* a = Get(id);
    if (!a || a->where != Where::depot || map.empty()) return false;
    a->where = Where::map; a->map = map; a->cargo.clear(); a->old.erase(map);
    return true;
}
bool Company::Depart(const std::string& id, const std::string& to, const std::string& cargo) {
    Asset* a = Get(id);
    if (!a || a->where != Where::map || to.empty() || to == a->map) return false;
    a->where = Where::road; a->to = to; a->cargo = cargo;
    return true;
}
bool Company::Arrive(const std::string& id, std::string* cargo) {
    Asset* a = Get(id);
    if (!a || a->where != Where::road) return false;
    a->where = Where::map; a->map = a->to; a->to.clear(); a->old.erase(a->map);
    if (cargo) *cargo = a->cargo;
    a->cargo.clear();
    return true;
}
bool Company::ToDepot(const std::string& id) {
    Asset* a = Get(id);
    if (!a) return false;
    a->where = Where::depot; a->map.clear(); a->to.clear(); a->cargo.clear();
    return true;
}

const Contract* Company::Active(const std::string& map) const {
    for (const Contract& c : contracts) if (!c.Supply() && c.map == map && c.stage == Stage::active) return &c;
    return nullptr;
}
bool Company::Offer(const Contract& c) {
    if (c.id.empty()) return false;
    if (Contract* old = Job(c.id)) {                               // not signed yet: it says what the mod's file says now. One that was won in bidding is a deal already
        if (old->stage == Stage::offered && old->winner.empty()) { *old = c; old->stage = Stage::offered; old->worked = 0; }
        return false;
    }
    contracts.push_back(c); contracts.back().stage = Stage::offered; contracts.back().worked = 0;
    return true;
}
bool Company::Accept(const std::string& id, std::string* why) {
    Contract* c = Job(id);
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    if (!c || c->stage != Stage::offered) return no("This contract is not on offer");
    if (const std::string l = Lacks(*c); !l.empty()) return no(("It needs " + l).c_str());
    if (reputation < c->needs) return no("The client wants a higher reputation");
    if (!c->Supply() && Active(c->map)) return no("You already have a contract on this map");
    if (Working() >= Jobs()) return no("That is more work than you can run at once: a bigger office helps");
    c->stage = Stage::active; for (Goal& g : c->goals) if (g.most) g.have = -1;
    Take("contract:" + id + ":advance", c->advance, "Advance for " + c->name, c->map);
    return true;
}
void Company::Measure(const std::string& map, const std::string& metric, double have) {
    for (Contract& c : contracts) if (c.map == map && c.stage == Stage::active) for (Goal& g : c.goals) if (g.metric == metric) { if (g.fresh && g.base < 0) g.base = have; g.have = g.fresh ? std::max(0.0, have - g.base) : have; }
}
Cents Contract::Off() const { return hours > 0 ? std::min(pays, (Cents)std::llround(std::max(0.0, worked - hours) * (double)late)) : 0; }
bool Company::Finish(const std::string& id, std::string* why) {
    Contract* c = Job(id);
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    if (!c || c->stage != Stage::active) return no("This contract is not under way"); if (c->Supply()) return no("It is done when the last load is there");
    if (!c->Ready()) return no("The work is not finished");
    const Cents off = c->Off();
    c->stage = Stage::done;
    if (!Did("contract:" + id + ":done")) reputation += c->hours > 0 && c->worked > c->hours ? c->reputation / 2 : c->reputation;
    Take("contract:" + id + ":pay", c->pays - off, off ? "Finished " + c->name + ", late" : "Finished " + c->name, c->map);
    ids.insert("contract:" + id + ":done");
    return true;
}
bool Company::GiveUp(const std::string& id) {
    Contract* c = Job(id);
    if (!c || c->stage != Stage::active) return false;
    c->stage = Stage::failed; reputation = std::max(0.0, reputation - c->reputation); if (c->Supply()) return true;      // the loads they have are paid for
    Book("contract:" + id + ":failed", -c->advance, "Advance for " + c->name + " paid back", c->map);
    return true;
}
void Company::Pass(const std::string& map, double hours) {
    if (!(hours > 0) || hours > 24) return;
    const double was = hour; hour += hours; if (!map.empty()) maps.insert(map);
    for (Contract& c : contracts) if ((c.map == map || c.Supply()) && c.stage == Stage::active) c.worked += hours;
    for (Asset& a : fleet) if (a.rate > 0 && a.where == Where::map && a.map == map) {
        a.hours += hours;
        if (a.hours >= 1) Bill(a, std::floor(a.hours));
    }
    Decide();
    for (double d = std::floor(was / DAY); d < std::floor(hour / DAY); d++) Day();
}

static const char* const WHERE[] = { "depot", "map", "road" };
static const char* const STAGE[] = { "offered", "active", "done", "failed", "tender", "lost" };
template <size_t N> static int Index(const char* const (&names)[N], const std::string& s) { for (size_t i = 0; i < N; i++) if (s == names[i]) return (int)i; return -1; }

static void PutContract(Table& t, const Contract& c) {
    t.Set("id", c.id).Set("name", c.name).Set("client", c.client).Set("map", c.map).Set("text", c.text).Set("advance", (double)c.advance).Set("pays", (double)c.pays)
        .Set("late", (double)c.late).Set("hours", c.hours).Set("reputation", c.reputation).Set("needs", c.needs).Set("stage", STAGE[(int)c.stage]).Set("worked", c.worked);
    if (!c.mods.empty()) t.Set("mods", Array(c.mods.begin(), c.mods.end()));
    if (c.Supply()) t.Set("wants", c.wants).Set("each", (double)c.each).Set("got", (double)c.got).Set("cut", (double)c.cut).Set("closes", c.closes);
    if (c.budget) t.Set("budget", (double)c.budget).Set("bid", (double)c.bid).Set("closes", c.closes).Set("answer", c.answer).Set("weight", c.weight).Set("winner", c.winner);
}
std::string Company::Save() const {
    Data d;
    d.top.Set("format", format).Set("name", name).Set("home", home).Set("money", (double)money).Set("reputation", reputation).Set("hour", hour).Set("bills", (double)bills).Set("tenders", (double)tenders);
    std::set<std::string> shown; for (const Entry& e : ledger) shown.insert(e.id);
    Array old; for (const std::string& id : ids) if (!shown.count(id) && id.rfind("bill:", 0) != 0 && id.rfind("till:", 0) != 0) old.push_back(id);   // bills are numbered: none comes twice
    d.top.Set("done", old);
    d.top.Set("maps", Array(maps.begin(), maps.end())); if (!clear.empty()) d.top.Set("clear", Array(clear.begin(), clear.end())); if (!leave.empty()) d.top.Set("leave", Array(leave.begin(), leave.end())); d.top.Set("saves", Array(saves.begin(), saves.end()));
    for (const Loan& l : loans) d.Add("loan").Set("id", l.id).Set("first", (double)l.first).Set("owed", (double)l.owed).Set("payment", (double)l.payment).Set("rate", l.rate).Set("missed", l.missed).Set("bank", l.bank);
    for (const Account& a : accounts) d.Add("account").Set("bank", a.bank).Set("balance", (double)a.balance).Set("average", a.average).Set("days", a.days);
    for (const Area& a : areas) d.Add("area").Set("kind", a.kind).Set("x", a.x).Set("z", a.z).Set("w", a.w).Set("l", a.l).Set("yaw", a.yaw).Set("paid", (double)a.paid);
    for (const Asset& a : fleet) d.Add("machine").Set("id", a.id).Set("item", a.item).Set("name", a.name).Set("rented", a.hold == Hold::rented).Set("where", WHERE[(int)a.where])
        .Set("map", a.map).Set("to", a.to).Set("value", (double)a.value).Set("rate", (double)a.rate).Set("hours", a.hours).Set("parks", a.parks).Set("cargo", a.cargo).Set("old", Array(a.old.begin(), a.old.end()));
    for (const Contract& c : contracts) {
        PutContract(d.Add("contract"), c);
        for (const Goal& g : c.goals) d.Add("goal").Set("contract", c.id).Set("metric", g.metric).Set("text", g.text).Set("need", g.need).Set("have", g.have).Set("most", g.most).Set("fresh", g.fresh).Set("base", g.base);
        for (const Rival& r : c.rivals) d.Add("rival").Set("contract", c.id).Set("name", r.name).Set("price", (double)r.price).Set("reputation", r.reputation);
    }
    for (const Paid& p : paid) d.Add("paid").Set("world", p.world).Set("sold", (double)p.sold).Set("jobs", Array(p.jobs.begin(), p.jobs.end())); for (const Paid& p : paid) for (const auto& [good, n] : p.shipped) d.Add("shipped").Set("world", p.world).Set("good", good).Set("amount", n);
    for (const Message& m : messages) d.Add("message").Set("text", m.text).Set("map", m.map).Set("from", m.from).Set("hour", m.hour).Set("read", m.read);
    for (const Entry& e : ledger) d.Add("entry").Set("id", e.id).Set("amount", (double)e.amount).Set("why", e.why).Set("map", e.map).Set("hour", e.hour);
    market.Save(&d); estate.Save(&d); Merge(&d, strange); d.sections.insert(d.sections.end(), odd.sections.begin(), odd.sections.end()); return Write(d);
}
bool Company::Load(const std::string& text, std::string* why) {
    Data d; Company c;
    auto no = [&](const std::string& w) { if (why) *why = w; return false; };
    std::string bad;
    if (!Parse(text, &d, &bad)) return no(bad);
    c.format = d.top.Number("format"); if (!(c.format >= 1 && c.format < 1e6)) return no("it has no version"); if (!d.top.Find("name")) return no("it does not name the company");
    const auto hold = [&](const char* list, const Table& t) { c.odd.sections.push_back({ list, true, t }); };
    c.name = d.top.Text("name"); c.home = d.top.Text("home"); c.money = Read(d.top.Number("money"));
    c.reputation = d.top.Number("reputation"); c.hour = d.top.Number("hour"); c.bills = (uint64_t)Read(d.top.Number("bills")); c.tenders = (uint64_t)Read(d.top.Number("tenders")); c.banks = banks; c.mods = mods; c.counted = counted; c.heard = heard;
    for (const std::string& id : d.top.Texts("done")) c.ids.insert(id);
    for (const std::string& m : d.top.Texts("maps")) c.maps.insert(m);
    for (const std::string& m : d.top.Texts("saves")) c.saves.insert(m); for (const std::string& m : d.top.Texts("clear")) c.clear.insert(m); for (const std::string& m : d.top.Texts("leave")) c.leave.insert(m);
    for (const Table* t : d.All("loan")) { Loan l; l.id = t->Text("id"); l.first = Read(t->Number("first")); l.owed = Read(t->Number("owed")); l.payment = Read(t->Number("payment")); l.rate = t->Number("rate"); l.missed = (int)t->Number("missed"); l.bank = t->Text("bank"); if (l.id.empty() || l.owed < 0 || l.payment <= 0) { hold("loan", *t); continue; } c.loans.push_back(l); }
    for (const Table* t : d.All("account")) { Account a; a.bank = t->Text("bank"); a.balance = Read(t->Number("balance")); a.average = t->Number("average"); a.days = (int)t->Number("days"); if (a.bank.empty() || a.balance < 0 || c.AccountAt(a.bank)) { hold("account", *t); continue; } c.accounts.push_back(a); }
    for (const Table* t : d.All("area")) { Area a; a.kind = t->Text("kind"); a.x = t->Number("x"); a.z = t->Number("z"); a.w = t->Number("w"); a.l = t->Number("l"); a.yaw = t->Number("yaw"); a.paid = Read(t->Number("paid")); if (a.kind == "garage") continue; if (AreaPrice(a.kind, 1) < 0) { hold("area", *t); continue; } c.areas.push_back(a); }
    for (const Table* t : d.All("machine")) {
        Asset a; const int w = Index(WHERE, t->Text("where"));
        a.id = t->Text("id"); a.item = t->Text("item"); a.name = t->Text("name"); a.hold = t->Flag("rented") ? Hold::rented : Hold::owned; a.map = t->Text("map"); a.to = t->Text("to");
        a.value = Read(t->Number("value")); a.rate = Read(t->Number("rate")); a.hours = t->Number("hours"); a.cargo = t->Text("cargo"); a.parks = t->Flag("parks", true); for (const std::string& m : t->Texts("old")) a.old.insert(m);
        if (a.id.empty() || w < 0 || c.Find(a.id)) { hold("machine", *t); continue; }
        a.where = (Where)w; c.fleet.push_back(a);
    }
    for (const Table* t : d.All("contract")) {
        Contract k; const int s = Index(STAGE, t->Text("stage"));
        k.id = t->Text("id"); k.name = t->Text("name"); k.client = t->Text("client"); k.map = t->Text("map"); k.text = t->Text("text"); k.advance = Read(t->Number("advance")); k.pays = Read(t->Number("pays"));
        k.late = Read(t->Number("late")); k.hours = t->Number("hours"); k.reputation = t->Number("reputation"); k.needs = t->Number("needs"); k.worked = t->Number("worked");
        k.budget = Read(t->Number("budget")); k.bid = Read(t->Number("bid")); k.closes = t->Number("closes"); k.answer = t->Number("answer"); k.weight = t->Number("weight"); k.winner = t->Text("winner"); k.mods = t->Texts("mods"); k.wants = t->Text("wants"); k.each = Read(t->Number("each")); k.got = Read(t->Number("got")); k.cut = Read(t->Number("cut"));
        if (k.id.empty() || s < 0 || c.Job(k.id)) { hold("contract", *t); continue; }
        k.stage = (Stage)s; c.contracts.push_back(k);
    }
    for (const Table* t : d.All("goal")) if (Contract* k = c.Job(t->Text("contract"))) k->goals.push_back({ t->Text("metric"), t->Text("text"), t->Number("need"), t->Number("have"), t->Flag("most"), t->Flag("fresh"), t->Number("base", -1) }); else hold("goal", *t);
    for (const Table* t : d.All("rival")) if (Contract* k = c.Job(t->Text("contract"))) k->rivals.push_back({ t->Text("name"), Read(t->Number("price")), t->Number("reputation") }); else hold("rival", *t);
    for (const Table* t : d.All("paid")) { Paid& p = c.In(t->Text("world")); p.sold = Read(t->Number("sold")); for (const std::string& j : t->Texts("jobs")) p.jobs.insert(j); }
    for (const Table* t : d.All("shipped")) if (const double n = t->Number("amount"); n > 0) c.In(t->Text("world")).shipped[t->Text("good")] = n; c.market.key = market.key; c.market.Load(d); c.strange = Strangers(d);
    for (const Table* t : d.All("message")) if (!t->Text("text").empty()) c.messages.push_back({ t->Text("text"), t->Text("map"), t->Text("from"), t->Number("hour"), t->Flag("read") });
    for (const Table* t : d.All("entry")) { c.ledger.push_back({ t->Text("id"), t->Text("why"), t->Text("map"), Read(t->Number("amount")), t->Number("hour") }); c.ids.insert(t->Text("id")); }
    c.estate.Load(d); c.estate.Mend(c.home, c.hour, &c.ids, c.ledger); *this = std::move(c);
    return true;
}
bool ReadContract(const Data& d, Contract* out, std::string* why) {
    const Table* t = d.One("contract");
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    if (!t) return no("there is no [contract]");
    Contract c;
    c.id = t->Text("id"); c.name = t->Text("name"); c.client = t->Text("client"); c.map = t->Text("map"); c.text = t->Text("text");
    c.advance = Read(t->Number("advance") * 100); c.pays = Read(t->Number("pays") * 100); c.late = Read(t->Number("late_per_hour") * 100);   // whole dollars in scenario files
    c.hours = t->Number("hours"); c.reputation = t->Number("reputation"); c.needs = t->Number("needs_reputation"); c.mods = t->Texts("mods");
    if (c.id.empty() || c.name.empty() || c.map.empty()) return no("a contract needs an id, a name and a map");
    if (c.advance < 0 || c.pays < 0 || c.late < 0 || c.hours < 0) return no("a contract's numbers cannot be below 0");
    for (const Table* g : d.All("goal")) {
        Goal x; x.metric = g->Text("metric"); x.text = g->Text("text"); x.most = g->Find("at_most") != nullptr; x.need = g->Number(x.most ? "at_most" : "at_least", 1); x.fresh = g->Flag("new");
        if (x.metric.empty() || x.text.empty()) return no("a goal needs a metric, and a text for the player");
        c.goals.push_back(x);
    }
    if (c.goals.empty()) return no("a contract needs a [[goal]]");
    *out = c;
    return true;
}
std::string Dollars(Cents c) {
    std::string n = std::to_string((c < 0 ? -c : c) / 100);
    for (int i = (int)n.size() - 3; i > 0; i -= 3) n.insert((size_t)i, " ");
    return (c < 0 ? "-$" : "$") + n;
}
void Company::See(const std::string& map, std::vector<Seen>* machines, const std::map<std::string, Cents>& prices, const std::function<bool(const std::string&)>& missing) {
    std::set<std::string> here; for (const Seen& s : *machines) here.insert(s.id);
    for (Asset& a : fleet) if (a.where == Where::map && a.map == map && !here.count(a.id) && !(missing && missing(a.item))) ToDepot(a.id);        // sent back through the game
    for (Seen& s : *machines) {
        if (s.id.empty()) {
            const auto waits = std::find_if(fleet.begin(), fleet.end(), [&](const Asset& a) { return a.where == Where::depot && a.item == s.item && !here.count(a.id); });
            if (waits != fleet.end()) s.id = waits->id;
            else {
                const auto p = prices.find(s.item); const std::string id = NewId(s.item);
                if (!Buy(id, s.item, s.name, s.free || s.paid >= 0 || p == prices.end() ? 0 : p->second, s.parks)) continue; if (s.paid > 0) Get(id)->value = s.paid;
                s.id = id;
            }
            here.insert(s.id);
        }
        Place(s.id, map);                                          // does nothing unless it was at the depot
    }
}
bool Company::Pack(const std::string& id, const std::string& to) {
    Asset* a = Get(id); if (!a || to.empty() || (a->where == Where::map && a->map == to) || (a->where == Where::road && a->to == to)) return false;
    if (a->where == Where::map) { a->old.insert(a->map); a->cargo.clear(); }
    a->where = Where::road; a->to = to; return true;
}
bool Company::Left(const std::string& id, const std::string& map) const { const Asset* a = Find(id); return a && a->old.count(map); }
void Company::Renew(const std::string& id, const std::string& map) { if (Asset* a = Get(id)) a->old.erase(map); }
void Company::Forget(const std::string& map) { for (Asset& a : fleet) a.old.erase(map); }
int Company::Bound(const std::string& map) const { int n = 0; for (const Asset& a : fleet) n += a.parks && ((a.where == Where::map && a.map == map) || (a.where == Where::road && a.to == map)); return n; }
bool Company::Stay(const std::string& id) { Asset* a = Get(id); if (!a || a->where != Where::road) return false; a->where = Where::map; a->to.clear(); a->cargo.clear(); return true; }
void Company::Load_(const std::string& id, const std::string& cargo) { if (Asset* a = Get(id); a && (a->where == Where::road || a->where == Where::depot)) a->cargo = cargo; }
void Company::Till(Cents amount, const std::string& why, const std::string& map) {
    if (!amount) return;
    if (!ledger.empty()) if (Entry& e = ledger.back(); e.id.rfind("till:", 0) == 0 && e.why == why && e.map == map && (e.amount < 0) == (amount < 0) && hour - e.hour < 1) { e.amount += amount; money += amount; return; }     // load after load sold: one line
    Book("till:" + std::to_string(++bills), amount, why, map);
}
Paid& Company::In(const std::string& world) { for (Paid& p : paid) if (p.world == world) return p; paid.push_back({ world, {}, 0 }); return paid.back(); }
bool Company::PayTask(const std::string& world, const std::string& task, Cents amount, const std::string& map) {
    if (!In(world).jobs.insert(task).second) return false;
    Till(amount, "Job pay", map); return true;
}
Cents Company::PaySold(const std::string& world, Cents* sold, Cents amount, const std::string& map) {
    const Cents had = *sold; *sold += amount; Paid& p = In(world);
    const Cents due = std::max<Cents>(0, *sold - std::max(p.sold, had)); p.sold = std::max(p.sold, *sold);
    Till(due, "Material sold", map); return due;
}
void Company::Settled(const std::string& world, const std::vector<std::string>& tasks, Cents sold) { Paid& p = In(world); p.jobs.insert(tasks.begin(), tasks.end()); p.sold = std::max(p.sold, sold); }
std::vector<std::string> TaskKeys(const std::vector<Task>& all) {
    std::map<std::string, int> seen; std::vector<std::string> out;
    for (const Task& t : all) { std::string k = std::to_string(t.kind) + ":" + t.name + ":" + std::to_string(t.pays); if (const int n = ++seen[k]; n > 1) k += "#" + std::to_string(n); out.push_back(k); }
    return out;
}
std::string Plain(const std::string& name) {
    std::string s; for (char c : name) if (c == '&') s += "and"; else if (c >= 'A' && c <= 'Z') s += (char)(c + 32); else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) s += c; return s;
}
void Company::Here(std::vector<std::string> names, std::set<std::string> metrics, bool all) {
    mods.clear(); for (const std::string& n : names) mods.push_back(Plain(n)); counted = std::move(metrics); heard = all;
    std::erase_if(contracts, [&](const Contract& c) { return c.stage == Stage::tender && !c.bid && !Lacks(c).empty(); });      // nobody has asked for it yet, and nobody can do it
}
std::string Company::Lacks(const Contract& c) const {
    std::string out; int n = 0; for (const std::string& m : c.mods) if (std::find(mods.begin(), mods.end(), Plain(m)) == mods.end()) { out += (n ? ", " : "") + m; n++; }
    if (n) return (n > 1 ? "the mods " : "the mod ") + out;
    if (heard && !c.Supply()) for (const Goal& g : c.goals) if (!counted.count(g.metric)) return "a mod that can check this: " + g.text;
    return "";
}
bool Company::Goods(const std::string& n, Cents price, const std::string& map) {
    if (price > money) return false;
    if (price > 0) Book("bill:" + std::to_string(++bills), -price, "Bought " + n, map);
    return true;
}
bool Company::Charge(const std::string& why, Cents amount, const std::string& map) {
    if (amount < 0 || amount > money) return false;
    if (amount) Book("bill:" + std::to_string(++bills), -amount, why, map);
    return true;
}

// ---- the bank
static constexpr double SECOND_HAND = 0.6, SEIZED = 0.5, OVERDRAFT = 0.01;
Cents Company::Owed() const { Cents n = 0; for (const Loan& l : loans) n += l.owed; return n; }
Cents Company::Worth() const { double n = 0; for (const Asset& a : fleet) if (a.hold == Hold::owned) n += (double)a.value * SECOND_HAND; return (Cents)std::llround(n); }
const Bank& Company::BankOf(const std::string& id) const { static const Bank plain; for (const Bank& b : banks) if (b.id == id) return b; return plain; }
const Account* Company::AccountAt(const std::string& bank) const { for (const Account& a : accounts) if (a.bank == bank) return &a; return nullptr; }
Cents Company::Saved() const { Cents n = 0; for (const Account& a : accounts) n += a.balance; return n; }
Cents Company::Credit(const Bank& b) const {
    const Account* a = AccountAt(b.id); if (reputation < b.needs || (b.member && !a)) return 0;
    const double most = std::min(b.most, b.lends + std::max(0.0, reputation) * b.trust) * 100 + (double)Worth() * b.against + (a ? std::min((double)a->balance, a->average) * b.saved : 0);
    Cents owed = 0; for (const Loan& l : loans) if (!b.blind || l.bank == b.id) { if (l.missed) return 0; owed += l.owed; }      // first what is late
    return std::max<Cents>(0, (Cents)most - owed);
}
double Company::Rate(const Bank& b) const { return std::clamp(b.rate - std::max(0.0, reputation) * b.better, std::min(b.least, b.rate), b.rate); }
bool Company::OpenAccount(const std::string& bank, Cents first, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = w; return false; }; const Bank& b = BankOf(bank);
    if (bank.empty() || b.id != bank) return no("There is no such bank"); if (AccountAt(bank)) return no("You have an account there already");
    if (reputation < b.needs) return no("They want a higher reputation"); if (first < b.opens) return no("That is less than an account there starts with");
    if (first > money) return no("The company does not have that much");
    accounts.push_back({ bank, 0, 0, 0 }); return first == 0 || Deposit(bank, first);
}
bool Company::Deposit(const std::string& bank, Cents amount) {
    for (Account& a : accounts) if (a.bank == bank) { if (amount <= 0 || !Charge("Put into " + BankOf(bank).name, amount, "")) return false; a.balance += amount; return true; } return false;
}
bool Company::Withdraw(const std::string& bank, Cents amount) {
    for (Account& a : accounts) if (a.bank == bank) { if (amount <= 0 || amount > a.balance) return false; a.balance -= amount; Book("bill:" + std::to_string(++bills), amount, "Taken out of " + BankOf(bank).name, ""); return true; } return false;
}
bool Company::CloseAccount(const std::string& bank) {
    for (const Loan& l : loans) if (l.bank == bank && BankOf(bank).member) return false;      // it lends to its members only
    for (size_t i = 0; i < accounts.size(); i++) if (accounts[i].bank == bank) { if (accounts[i].balance) Withdraw(bank, accounts[i].balance); accounts.erase(accounts.begin() + (int64_t)i); return true; } return false;
}
Cents Company::Payment(Cents amount, double rate, int days) {
    if (days < 1) days = 1;
    return (Cents)std::ceil(rate > 0 ? (double)amount * rate / (1 - std::pow(1 + rate, -days)) : (double)amount / days);
}
void Company::Lend(Cents amount, double rate, int days, const std::string& bank) {
    Loan l; l.bank = bank; l.id = "loan:" + std::to_string(++bills); l.first = l.owed = amount; l.rate = rate; l.payment = Payment(amount, rate, days);
    loans.push_back(l); Take(l.id, amount, bank.empty() ? "Loan from the bank" : "Loan from " + BankOf(bank).name);
}
bool Company::Borrow(Cents amount, int days, std::string* why, const Bank& b) {
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    if (amount <= 0 || days < 1) return no("That is no loan"); if (days > b.longest) return no("They do not lend for that long");
    if (loans.size() >= 5) return no("Five loans at once are enough");
    if (amount > Credit(b)) return no("The bank will not lend that much");
    Lend(amount, Rate(b), days, b.id); return true;
}
bool Company::Repay(const std::string& id, Cents amount) {
    for (size_t i = 0; i < loans.size(); i++) if (loans[i].id == id) {
        Loan& l = loans[i]; amount = std::min(amount, l.owed); if (amount <= 0 || !Charge("Loan paid back", amount, "")) return false;
        l.owed -= amount; if (amount >= l.payment) l.missed = 0;
        if (l.owed <= 0) loans.erase(loans.begin() + (int64_t)i);
        return true;
    }
    return false;
}
// The bank sells what covers the debt with the least left over; if nothing does, the dearest.
void Company::Seize(Loan& l) {
    const Cents late = std::min(l.owed, l.payment * l.missed); Asset* best = nullptr;
    auto brings = [](const Asset& a) { return (Cents)std::llround((double)a.value * SEIZED); };
    for (Asset& a : fleet) if (a.hold == Hold::owned && a.where != Where::road && brings(a) > 0) {
        const bool enough = brings(a) >= late, best_enough = best && brings(*best) >= late;
        if (!best || (enough && !best_enough) || (enough == best_enough && (enough ? a.value < best->value : a.value > best->value))) best = &a;
    }
    if (!best) { reputation = std::max(0.0, reputation - 2); news.push_back("The bank found no machine to take. You lost 2 reputation"); return; }
    const Cents got = brings(*best), pays = std::min(got, l.owed); const std::string n = best->name;
    Book("bill:" + std::to_string(++bills), got, "The bank sold " + n, ""); Book("bill:" + std::to_string(++bills), -pays, "Loan paid back by the bank", "");
    l.owed -= pays; l.missed = 0; fleet.erase(fleet.begin() + (best - fleet.data())); news.push_back("The bank has taken " + n);
}
void Company::Day() {
    if (money < 0) Book("bill:" + std::to_string(++bills), -(Cents)std::ceil((double)-money * OVERDRAFT), "Interest on the overdraft", "");
    for (Loan& l : loans) {
        const Bank& b = BankOf(l.bank); l.owed += (Cents)std::ceil((double)l.owed * l.rate); const Cents due = std::min(l.payment, l.owed);
        if (const Account* a = l.bank.empty() ? nullptr : AccountAt(l.bank); a && due > money && money >= 0 && a->balance >= due - money) { Withdraw(l.bank, due - money); news.push_back(b.name + " took a payment out of your account there"); }      // it helps itself before it calls it late
        if (due <= money) { Book("bill:" + std::to_string(++bills), -due, "Loan payment", ""); l.owed -= due; l.missed = 0; }
        else {
            l.missed++; l.owed += (Cents)std::ceil((double)due * b.late); reputation = std::max(0.0, reputation - 1);
            news.push_back(l.missed < b.patience ? "You missed a loan payment of " + Dollars(due) : "Too many payments missed: " + b.name + " takes a machine");
            if (l.missed >= b.patience) Seize(l);
        }
    }
    std::erase_if(loans, [](const Loan& l) { return l.owed <= 0; });
    for (Account& a : accounts) { a.balance += (Cents)std::floor((double)a.balance * BankOf(a.bank).savings); a.average += ((double)a.balance - a.average) * .1; a.days++; }
}
std::vector<std::string> Company::News() { return std::exchange(news, {}); }
bool Company::Told(const std::string& text, const std::string& map) const { return std::any_of(messages.begin(), messages.end(), [&](const Message& m) { return m.text == text && m.map == map; }); }
bool Company::Tell(const std::string& text, const std::string& map, const std::string& from) {
    if (text.empty()) return false;
    for (const Message& m : messages) if (m.text == text && m.map == map && m.from == from && hour - m.hour < 1) return false;
    messages.push_back({ text.substr(0, 500), map, from.substr(0, 60), hour, false });
    if (messages.size() > KEPT) messages.erase(messages.begin(), messages.begin() + (ptrdiff_t)(messages.size() - KEPT));
    return true;
}
int Company::Unread() const { return (int)std::count_if(messages.begin(), messages.end(), [](const Message& m) { return !m.read; }); }
void Company::ReadAll() { for (Message& m : messages) m.read = true; }
void Company::ClearMessages() { messages.clear(); }

// ---- the headquarters
double Company::M2(const std::string& kind) const { double n = 0; for (const Area& a : areas) if (a.kind == kind) n += a.M2(); return n; }
int Company::Jobs() const { return std::min(8, BASE_JOBS + (int)(M2("office") / 30)); }
int Company::Working() const { int n = 0; for (const Contract& c : contracts) n += c.stage == Stage::active; return n; }
double Company::GoodsPart() const { const double m = M2("yard"); return m >= 600 ? .75 : m >= 300 ? .82 : m >= 100 ? .9 : 1; }
double Company::MixPart() const { return M2("plant") >= 100 ? .55 : 1; }
Cents Company::AreaPrice(const std::string& kind, double m2) {
    const double per = kind == "yard" ? 30 : kind == "plant" ? 90 : kind == "office" ? 250 : -1;
    return per < 0 ? -1 : (Cents)std::llround(per * m2) * 100;
}
static bool Over(const Area& a, const Area& b) {                   // two turned rectangles share ground
    const Area* q[2] = { &a, &b };
    for (int k = 0; k < 2; k++) for (int side = 0; side < 2; side++) {
        const double t = q[k]->yaw + side * 1.5707963267948966, ax = std::sin(t), az = std::cos(t);
        auto reach = [&](const Area& r) { return std::fabs(std::cos(r.yaw) * ax - std::sin(r.yaw) * az) * r.w / 2 + std::fabs(std::sin(r.yaw) * ax + std::cos(r.yaw) * az) * r.l / 2; };
        if (std::fabs((b.x - a.x) * ax + (b.z - a.z) * az) >= reach(a) + reach(b) - .05) return false;
    }
    return true;
}
bool Company::AddArea(const Area& a, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    const Cents price = AreaPrice(a.kind, a.M2());
    if (price < 0) return no("There is no such area");
    if (a.w < 4 || a.l < 4) return no("At least 4 m each way");
    if (a.w > 80 || a.l > 80) return no("At most 80 m each way");
    for (const Area& b : areas) if (Over(a, b)) return no("It lies over another area");
    if (!Charge("Built a " + a.kind, price, home)) return no("The company does not have the money");
    areas.push_back(a); areas.back().paid = price; return true;
}
bool Company::RemoveArea(size_t i) {
    if (i >= areas.size()) return false;
    if (const Cents back = areas[i].paid / 2) Book("bill:" + std::to_string(++bills), back, "Gave up the " + areas[i].kind, home);
    areas.erase(areas.begin() + (int64_t)i); return true;
}
void Company::MoveHome(const std::string& map) { if (map.empty() || map == home) return; while (!areas.empty()) RemoveArea(areas.size() - 1); home = map; }

// ---- work out for bids
double Company::Score(Cents price, Cents budget, double rep, double weight) {
    rep = std::max(0.0, rep); return (double)price / (double)std::max<Cents>(1, budget) - weight * .35 * rep / (rep + 12);      // with all the weight on it, the best name is worth a third of the budget
}
bool Company::Tender(const Contract& c) {
    if (c.id.empty() || c.budget <= 0 || Job(c.id) || !Lacks(c).empty()) return false;
    contracts.push_back(c); Contract& k = contracts.back(); k.stage = Stage::tender; k.bid = 0; k.answer = 0; k.worked = 0; return true;
}
bool Company::Bid(const std::string& id, Cents price, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = w; return false; }; Contract* c = Job(id);
    if (!c || c->stage != Stage::tender) return no("Bids for this are closed");
    if (const std::string l = Lacks(*c); !l.empty()) return no(("It needs " + l).c_str());
    if (reputation < c->needs) return no("The client wants a higher reputation");
    if (price < c->budget / 5) return no("That is too low for this work"); if (price > c->budget * 3 / 2) return no("That is far more than they can spend");
    c->bid = price; if (!c->answer) c->answer = hour + .25; return true;
}
void Company::Decide() {
    for (Contract& c : contracts) if (c.stage == Stage::tender && c.bid && hour >= c.answer) {
        const Rival* best = nullptr; for (const Rival& r : c.rivals) if (!best || Score(r.price, c.budget, r.reputation, c.weight) < Score(best->price, c.budget, best->reputation, c.weight)) best = &r;
        const bool dear = c.bid > c.budget * 11 / 10;
        if (!dear && (!best || Score(c.bid, c.budget, reputation, c.weight) <= Score(best->price, c.budget, best->reputation, c.weight))) {
            c.stage = Stage::offered; c.winner = name; c.pays = c.bid - c.bid / 5; c.advance = c.bid / 5; news.push_back("You won the bid: " + c.name + " for " + Dollars(c.bid));
        } else { c.stage = Stage::lost; c.winner = best ? best->name : ""; news.push_back(best ? best->name + " got " + c.name : "Your price for " + c.name + " was too high"); }
    }
    std::erase_if(contracts, [&](const Contract& c) { return ((c.stage == Stage::tender && !c.bid) || (c.stage == Stage::offered && c.Supply() && c.closes > 0)) && hour >= c.closes; });
    int kept = 0; for (size_t i = contracts.size(); i-- > 0;) if (contracts[i].stage == Stage::lost && ++kept > 8) contracts.erase(contracts.begin() + (int64_t)i);
}
}

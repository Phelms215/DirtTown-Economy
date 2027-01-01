// Loads that leave by the edge of the map: to a client whose contract asks for them, or to whoever buys at today's price.
#include "supply.h"
#include "web.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace economy {
std::string EachText(Cents c) { if (c >= 10000 || c % 100 == 0) return Dollars(c); char s[32]; snprintf(s, sizeof s, "$%lld.%02d", (long long)(c / 100), (int)(c % 100)); return s; }
static double Short(const Contract& c) { return c.goals.empty() ? 0 : std::max(0., c.goals[0].need - c.goals[0].have); }
Cents Sum(const std::vector<Lot>& lots) { Cents n = 0; for (const Lot& l : lots) n += l.sum; return n; }

std::vector<Lot> Company::Ask(const std::string& world, const std::map<std::string, double>& shipped, Cents sold, const std::vector<Portion>& load, bool deliver) const {
    std::vector<Lot> out; std::map<std::string, double> by; for (const Portion& p : load) if (p.amount > 0 && std::isfinite(p.amount)) by[p.good] += p.amount;
    const Paid* paid_ = nullptr; for (const Paid& p : paid) if (p.world == world) paid_ = &p;
    // What left the map once and is there again, because an older save was loaded, brings nothing: counted by the amount, and in dollars together with what the game's own selling points paid
    double value = 0; for (const auto& [id, n] : by) value += n * (double)market.Each(id, hour); double part = 1;
    if (paid_ && value >= 1) part = std::clamp(((double)sold + value - (double)std::max(paid_->sold, sold)) / value, 0., 1.);
    for (const auto& [id, n] : by) {
        const auto h = shipped.find(id); const double had = h == shipped.end() ? 0 : h->second; double was = had; if (paid_) if (const auto k = paid_->shipped.find(id); k != paid_->shipped.end()) was = std::max(was, k->second);
        const double share = std::min(part, std::clamp((had + n - was) / n, 0., 1.)); double left = n * share, all = n;
        if (deliver && left > 0) {
            std::vector<const Contract*> who; for (const Contract& c : contracts) if (c.Supply() && c.stage == Stage::active && c.wants == id && Short(c) > 0) who.push_back(&c);
            std::stable_sort(who.begin(), who.end(), [](const Contract* a, const Contract* b) { return a->hours - a->worked < b->hours - b->worked; });      // the one that has the least time left
            for (const Contract* c : who) if (left > 0) {
                Lot l; l.good = id; l.contract = c->id; l.fresh = std::min(left, Short(*c)); l.amount = l.fresh / share; l.each = c->each; l.sum = std::max<Cents>(0, std::llround(l.fresh * (double)c->each) - std::max<Cents>(0, c->Off() - c->cut));
                out.push_back(l); left -= l.fresh; all -= l.amount; if (all < 1e-6) left = all = 0;
            }
        }
        if (all > 0) { Lot l; l.good = id; l.amount = all; l.fresh = left; l.each = market.Each(id, hour); l.sum = std::llround(left * (double)l.each); out.push_back(l); }
    }
    std::stable_sort(out.begin(), out.end(), [](const Lot& a, const Lot& b) { return a.contract.empty() != b.contract.empty() ? !a.contract.empty() : a.sum != b.sum ? a.sum > b.sum : a.amount > b.amount; }); return out;
}
std::vector<Lot> Company::Ship(const std::string& world, std::map<std::string, double>* shipped, Cents* sold, const std::vector<Portion>& load, bool deliver, const std::string& map) {
    const std::vector<Lot> lots = Ask(world, *shipped, *sold, load, deliver); Paid& p = In(world); double value = 0; std::map<std::string, double> by;
    for (const Lot& l : lots) { by[l.good] += l.amount; value += l.amount * (double)market.Each(l.good, hour); }
    for (const auto& [id, n] : by) { double& s = (*shipped)[id]; s += n; double& most = p.shipped[id]; most = std::max(most, s); }
    *sold += std::llround(value); p.sold = std::max(p.sold, *sold);
    for (const Lot& l : lots) {
        if (l.contract.empty()) { Till(l.sum, "Material sold", map); market.Sold(l.good, l.fresh, hour); continue; }
        Contract& c = *Job(l.contract); c.cut += std::min<Cents>(std::max<Cents>(0, c.Off() - c.cut), std::llround(l.fresh * (double)c.each)); c.got += l.sum; c.goals[0].have += l.fresh; Till(l.sum, "Delivered to " + c.client, map);
        if (Short(c) > std::max(.05, c.goals[0].need * .005)) continue;      // nobody sends a truck for the last shovel
        c.goals[0].have = c.goals[0].need; c.stage = Stage::done; if (!Did("contract:" + c.id + ":done")) reputation += c.hours > 0 && c.worked > c.hours ? c.reputation / 2 : c.reputation;
        ids.insert("contract:" + c.id + ":done"); news.push_back(c.client + " has all it ordered: " + c.name + ", for " + Dollars(c.got));
    }
    return lots;
}
bool Company::Want(Contract c) {
    if (c.id.empty() || c.client.empty() || c.wants.empty() || c.each <= 0 || c.goals.empty() || !(c.goals[0].need > 0) || Job(c.id) || Did("contract:" + c.id + ":done")) return false;
    c.map.clear(); c.advance = c.got = c.cut = 0; c.pays = std::llround(c.goals[0].need * (double)c.each); c.stage = Stage::offered; c.worked = 0; c.goals.resize(1); c.goals[0].metric = SUPPLY; c.goals[0].have = 0; c.goals[0].most = c.goals[0].fresh = false; contracts.push_back(std::move(c)); return true;
}
std::string WantName(const Good& g, double n) { return Amount(g, n) + (g.one == "t" ? " of " + g.name : g.many == g.name || g.one == g.name ? "" : " of " + g.name); }

bool MakeWant(const Market& m, const std::vector<Buyer>& buyers, uint64_t n, double hour, double reputation, const std::function<bool(const std::string& map)>& open, const std::set<std::string>& taken, Contract* out) {
    struct Fit { const Good* g; double t; }; std::vector<Fit> fit; Dice d(Seed(m.key + "/wants", n));
    for (const auto& [id, g] : m.Goods()) {
        if (!(g.price > 0) || g.one != "t" || taken.count(id) || std::none_of(buyers.begin(), buyers.end(), [&, i = id](const Buyer& b) { return std::find(b.wants.begin(), b.wants.end(), i) != b.wants.end(); })) continue;
        double t = 0; for (const auto& [map, lies] : g.maps) if (open(map)) t = std::max(t, lies); if (t >= 36) fit.push_back({ &g, t });
    }
    if (fit.empty()) return false; const Fit f = fit[d.Of(fit.size())]; const Good& g = *f.g; std::vector<const Buyer*> who; for (const Buyer& b : buyers) if (std::find(b.wants.begin(), b.wants.end(), g.id) != b.wants.end()) who.push_back(&b);
    const Buyer& b = *who[d.Of(who.size())]; const double most = reputation >= 6 || d.One() < .25 ? 1e9 : reputation >= 3 ? 75000 : 45000;      // most of them are for whoever is there, and a few a little out of reach
    double t = std::min({ (12000 + 78000 * std::pow(d.One(), 1.5)) / g.price, most / (g.price * 1.3), 430., f.t / 1.5 }); t = t >= 100 ? std::floor(t / 20) * 20 : std::floor(t / 5) * 5; if (t < 5) return false;
    double each = std::max(g.price * (1.08 + .2 * d.One()), (double)m.Each(g.id, hour) / 100 * 1.05); if (g.top > 0) each = std::min(each, g.top * .97);      // or one would buy it to sell it
    Contract c; c.id = "supply:" + std::to_string(n) + ":" + g.id; c.wants = g.id; c.each = each >= 20 ? std::llround(each) * 100 : std::llround(each * 20) * 5; c.client = b.name; c.text = b.text; c.name = WantName(g, t);
    const double all = t * (double)c.each / 100; if (all < 1500) return false; c.hours = std::ceil(4 + t / 24 * (1 + .6 * d.One())); c.late = (Cents)std::max(1., std::round(all / 100)) * 100; c.reputation = std::clamp(std::round(all / 25000), 1., 4.); c.needs = all > 75000 ? 6 : all > 45000 ? 3 : 0;
    if (c.needs > reputation + 4) return false; c.closes = hour + 10 + std::floor(d.One() * 14); c.goals.push_back({ SUPPLY, "Brought to the edge of a map, in t", t }); *out = c; return true;
}

static std::string Cargo(const Company& c, const std::vector<Lot>& lots) {   // "24 t of iron ore", "24 t: iron ore 18, rock 6"
    std::vector<std::pair<const Good*, double>> by; static const Good none; double all = 0; bool tons = true;
    for (const Lot& l : lots) { const Good* g = c.market.Find(l.good); if (!g) g = &none; auto k = std::find_if(by.begin(), by.end(), [&](const auto& x) { return x.first == g; }); if (k == by.end()) by.push_back({ g, l.amount }); else k->second += l.amount; all += l.amount; tons &= g->one == "t"; }
    std::erase_if(by, [&](const auto& x) { return by.size() > 1 && x.first->one == "t" && x.second < std::max(.1, all * .01); });
    if (by.size() == 1) return WantName(*by[0].first, by[0].second); std::string s; if (tons) s = Amount(*by[0].first, all) + ": "; int n = 0;
    for (const auto& [g, a] : by) { if (n == 3) { s += " and more"; break; } s += (n++ ? ", " : "") + (tons ? g->name + " " + Figure(a) : WantName(*g, a)); } return s;
}
Prompt Say(const Company& c, const std::vector<Lot>& lots, bool onward) {
    Prompt p; if (lots.empty()) return p; const Cents sum = Sum(lots); const Contract* to = nullptr; std::vector<Lot> first, rest; double n = 0, lost = 0, all = 0;
    for (const Lot& l : lots) { all += l.amount; lost += l.amount - l.fresh; if (!l.contract.empty() && !to) for (const Contract& k : c.Contracts()) if (k.id == l.contract) to = &k; if (to && l.contract == to->id) first.push_back(l), n += l.amount; else if (l.sum > 0) rest.push_back(l); }
    if (to) {
        const Good* g = c.market.Find(to->wants); static const Good none; if (!g) g = &none; p.title = to->client + " is waiting for this"; p.deliver = true;
        p.state = "Deliver " + WantName(*g, n) + " to " + to->client + "? " + Figure(to->goals[0].have) + " of " + Amount(*g, to->goals[0].need) + " so far";
        p.first = "Deliver it, " + Dollars(sum); p.second = onward ? "Sell it, or choose where to go" : "Sell it instead";
        if (!rest.empty()) p.hint = "What is more than they need is sold at today's price: " + Cargo(c, rest); else if (to->hours > 0 && to->worked > to->hours) p.hint = "It is late. That costs " + Dollars(to->late) + " for each hour";
        bool other = false; for (const Lot& l : rest) other |= l.good != to->wants; if (other) p.hint = "The rest of the load goes too: " + Cargo(c, rest);
    } else {
        p.title = "Sell the load"; const std::string what = Cargo(c, lots); int priced = 0; const Lot* one = nullptr; for (const Lot& l : lots) if (l.amount >= all * .01) priced++, one = &l; const Good* g = one ? c.market.Find(one->good) : nullptr;
        p.state = what + (priced == 1 && g ? ", " + EachText(one->each) + " a " + g->one : ""); p.first = "Sell it for " + Dollars(sum); p.second = onward ? "Choose where to go" : ""; p.hint = "You stay here with the empty truck";
    }
    if (lost > all * .02) p.hint = sum > 0 ? "Part of it was paid before you went back to an older save" : "It was paid before you went back to an older save, so it brings nothing now"; return p;
}
std::string Told(const Company& c, const std::vector<Lot>& lots) {
    std::string s; std::vector<Lot> rest; for (const Lot& l : lots) {
        if (l.contract.empty()) { rest.push_back(l); continue; } const Contract* k = nullptr; for (const Contract& x : c.Contracts()) if (x.id == l.contract) k = &x; const Good* g = c.market.Find(l.good); if (!k || !g) continue;
        s += (s.empty() ? "" : ". ") + k->client + " has paid " + Dollars(l.sum) + " for " + WantName(*g, l.amount); if (k->stage == Stage::active) s += ", " + Figure(k->goals[0].have) + " of " + Amount(*g, k->goals[0].need) + " so far";
    }
    if (const Cents sum = Sum(rest); !rest.empty() && (sum > 0 || s.empty())) s += (s.empty() ? "Sold: " : ". Sold: ") + Cargo(c, rest) + ", " + Dollars(sum); return s;
}
}

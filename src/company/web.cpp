#include "web.h"
#include <algorithm>
#include <cmath>

namespace economy {
uint64_t Dice::Next() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
uint64_t Seed(const std::string& t, uint64_t n) { uint64_t h = 1469598103934665603ull; for (unsigned char c : t) h = (h ^ c) * 1099511628211ull; return h ^ (n * 0x9E3779B97F4A7C15ull); }

static std::string Low(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
template <class T, class F> static void Keep(std::vector<T>& all, const T& one, F same) { for (T& t : all) if (same(t)) { t = one; return; } all.push_back(one); }

void Web::Read(const Data& d, const std::string& mod, std::vector<std::string>* wrong) {
    auto no = [&](const std::string& w) { if (wrong) wrong->push_back(w); };
    static const char* const KINDS[] = { "shop", "used", "rental", "bank", "bids", "loose", "finance", "land", "page", "own" }, * const SORTS[] = { "vehicle", "trailer", "attachment", "piece" };
    for (const Table* t : d.All("site")) {
        Site s; s.address = Low(t->Text("address")); s.title = t->Text("title"); s.slogan = t->Text("slogan"); s.kind = t->Text("kind", "page"); s.bank = t->Text("bank"); s.text = t->Text("text"); s.sells = t->Texts("sells"); s.mod = mod;
        s.page = t->Text("page"); s.panel = t->Text("panel"); s.ink = t->Text("ink"); s.muted = t->Text("muted"); s.accent = t->Text("accent"); s.on_accent = t->Text("on_accent"); s.head = t->Text("head"); s.on_head = t->Text("on_head"); s.font = t->Text("font");
        s.round = std::clamp(t->Number("round", 4), 0.0, 16.0); s.marked = t->Flag("bookmark", false);
        if (s.address.empty() || s.title.empty() || s.address.find_first_of("/ ") != std::string::npos) { no("a [[site]] needs an address without / or spaces, and a title"); continue; }
        if (std::find(std::begin(KINDS), std::end(KINDS), s.kind) == std::end(KINDS)) { no(s.address + ": there is no kind '" + s.kind + "'"); continue; }
        if (s.kind == "bank" && s.bank.empty()) { no(s.address + ": a bank's site names its bank"); continue; }
        Keep(sites, s, [&](const Site& o) { return o.address == s.address; });
    }
    for (const Table* t : d.All("bank")) {
        Bank b; b.id = t->Text("id"); b.name = t->Text("name", b.id); b.savings = t->Number("savings") / 100; b.rate = t->Number("rate", 1.2) / 100; b.least = t->Number("least", .4) / 100; b.better = t->Number("better", .03) / 100;      // percent a day in the file
        b.lends = t->Number("lends", 50000); b.trust = t->Number("trust", 10000); b.most = t->Number("most", 5000000); b.against = t->Number("against", 1); b.saved = t->Number("saved"); b.needs = t->Number("needs_reputation"); b.late = t->Number("late", 2) / 100;
        b.patience = (int)t->Number("patience", 3); b.longest = (int)t->Number("longest", 120); b.opens = (Cents)std::llround(t->Number("opens") * 100); b.member = t->Flag("members_only"); b.blind = t->Flag("asks_nothing");
        if (b.id.empty()) { no("a [[bank]] needs an id"); continue; }
        if (b.savings < 0 || b.savings > .05 || b.rate < 0 || b.rate > .25 || b.lends < 0 || b.patience < 1 || b.longest < 1 || b.opens < 0) { no("bank " + b.id + ": a number is out of range"); continue; }
        Keep(banks, b, [&](const Bank& o) { return o.id == b.id; });
    }
    for (const Table* t : d.All("category")) {
        Category c; c.id = t->Text("id"); c.title = t->Text("title", c.id); c.sort = t->Text("sort"); c.items = t->Texts("items"); c.words = t->Texts("words"); c.rest = t->Flag("rest"); for (std::string& w : c.words) w = Low(w);
        if (c.id.empty()) { no("a [[category]] needs an id"); continue; }
        if ((c.rest || !c.sort.empty()) && std::find(std::begin(SORTS), std::end(SORTS), c.sort) == std::end(SORTS)) { no("category " + c.id + ": sort is vehicle, trailer, attachment or piece"); continue; }
        Keep(categories, c, [&](const Category& o) { return o.id == c.id; });
    }
    if (const Table* t = d.One("place")) for (const auto& [k, v] : t->keys) placed[k] = t->Text(k);
    for (const Table* t : d.All("loose")) {
        Loose l; l.id = t->Text("id"); l.title = t->Text("title", l.id); l.about = t->Text("about"); l.look = t->Text("look", "dirt"); l.price = t->Number("price", -1);
        if (l.id.empty() || !(l.price > 0)) { no("a [[loose]] needs the game's name of a material as its id, and a price for one m3"); continue; }
        Keep(loose, l, [&](const Loose& o) { return o.id == l.id; });
    }
    for (const Table* t : d.All("buyer")) {
        Buyer b; b.name = t->Text("name"); b.text = t->Text("text"); b.wants = t->Texts("wants"); if (b.name.empty() || b.wants.empty()) { no("a [[buyer]] needs a name, and what it wants"); continue; } Keep(buyers, b, [&](const Buyer& o) { return o.name == b.name; });
    }
    for (const Table* t : d.All("built")) { Built b{ t->Text("metric"), t->Number("each", -1) }; if (b.metric.empty() || !(b.each >= 0 && b.each <= 1e7)) { no("a [[built]] needs a metric, and dollars for each"); continue; } Keep(built, b, [&](const Built& o) { return o.metric == b.metric; }); }
    for (const Table* t : d.All("contractor")) {
        Firm f; f.name = t->Text("name"); f.reputation = t->Number("reputation"); f.low = t->Number("low", .7); f.high = t->Number("high", 1);
        if (f.name.empty() || f.low <= 0 || f.high < f.low) { no("a [[contractor]] needs a name, and low below high"); continue; }
        Keep(firms, f, [&](const Firm& o) { return o.name == f.name; });
    }
    for (const Table* t : d.All("job")) {
        JobKind k; k.id = t->Text("id"); k.name = t->Text("name"); k.client = t->Text("client"); k.text = t->Text("text"); k.building = t->Text("building"); k.base = t->Number("base"); k.hours = t->Number("hours"); k.needs = t->Number("needs_reputation");
        k.reputation = t->Number("reputation", 1); k.weight = std::clamp(t->Number("name_counts", .4), 0.0, 1.0); k.maps = t->Texts("maps"); k.mods = t->Texts("mods");
        for (const Table* g : d.All("job_goal")) if (g->Text("job") == k.id) {
            JobGoal x; x.metric = g->Text("metric"); x.text = g->Text("text"); x.from = g->Number("from", 1); x.to = g->Number("to", x.from); x.step = g->Number("step", 1); x.each = g->Number("each"); x.material = g->Number("material");
            if (x.text.empty()) { no("job " + k.id + ": a goal needs a text for the player"); continue; } if (x.metric.empty() || x.from <= 0 || x.to < x.from || x.step <= 0 || x.each < 0) { no("job " + k.id + ": a goal's numbers make no sense"); continue; } k.goals.push_back(x);
        }
        if (k.id.empty() || k.name.empty() || k.goals.empty()) { no("a [[job]] needs an id, a name and a [[job_goal]]"); continue; }
        Keep(jobs, k, [&](const JobKind& o) { return o.id == k.id; });
    }
}
double Web::Each(const std::string& metric) const {
    for (const Built& b : built) if (b.metric == metric) return b.each;
    double least = 0; for (const JobKind& j : jobs) for (const JobGoal& g : j.goals) if (g.metric == metric && g.material > 0 && (least <= 0 || g.material < least)) least = g.material; return least;
}
const Site* Web::Find(const std::string& a) const { const std::string l = Low(a); for (const Site& s : sites) if (s.address == l) return &s; return nullptr; }
const Category* Web::Of(const Ware& w) const {
    if (const auto p = placed.find(w.id); p != placed.end()) for (const Category& c : categories) if (c.id == p->second) return &c;
    for (const Category& c : categories) if (std::find(c.items.begin(), c.items.end(), w.id) != c.items.end()) return &c;
    const std::string t = Low(w.id + " " + w.title);
    for (const Category& c : categories) if (c.sort.empty() || c.sort == w.sort) for (const std::string& x : c.words) if (!x.empty() && t.find(x) != std::string::npos) return &c;
    for (const Category& c : categories) if (c.rest && c.sort == w.sort) return &c;
    return nullptr;
}
bool Web::Sells(const Site& s, const Ware& w) const {
    if ((s.kind == "used" || s.kind == "rental") && w.sort == "piece") return false;
    if (s.sells.empty()) return true; const Category* c = Of(w); return c && std::find(s.sells.begin(), s.sells.end(), c->id) != s.sells.end();
}
std::vector<Used> Web::Yard(const std::vector<Ware>& all, const std::string& company, int day, int most) const {
    std::vector<const Ware*> fit; for (const Ware& w : all) if (w.sort != "piece" && w.price >= 400000) fit.push_back(&w);
    std::sort(fit.begin(), fit.end(), [](const Ware* a, const Ware* b) { return a->id < b->id; });
    const int round = std::max(0, day) / 2; Dice d(Seed(company, (uint64_t)round + 1)); std::vector<Used> out;                      // every second day another lot
    for (int tries = 0; (int)out.size() < most && tries < most * 6 && !fit.empty(); tries++) {
        const Ware& w = *fit[d.Of(fit.size())]; const double part = .45 + .35 * d.One(); if (std::any_of(out.begin(), out.end(), [&](const Used& u) { return u.item == w.id; })) continue;
        Used u; u.item = w.id; u.id = "used:" + std::to_string(round) + ":" + w.id; u.part = part; u.price = (Cents)std::llround((double)w.price * part / 10000) * 10000;
        u.upkeep = std::max<Cents>(100, (Cents)std::llround((double)w.price * (1 - part) / 200000) * 100); out.push_back(u);        // the more worn, the more it costs to keep going
    }
    return out;
}
bool Web::Make(const JobKind& k, uint64_t n, const std::string& map, double hour, Contract* out) const {
    if (k.goals.empty() || map.empty()) return false; Dice d(Seed(k.id + map, n)); Contract c; double sum = k.base, worst = 0;
    c.id = "bid:" + std::to_string(n) + ":" + k.id; c.name = k.name; c.client = k.client; c.text = k.text; c.map = map; c.mods = k.mods; c.weight = k.weight; c.needs = k.needs;
    for (const JobGoal& g : k.goals) {
        const size_t steps = (size_t)std::floor((g.to - g.from) / g.step + 1e-6) + 1; const double need = g.from + g.step * (double)d.Of(steps);
        c.goals.push_back({ g.metric, g.text, need, 0, false, true }); sum += need * g.each; worst = std::max(worst, g.from > 0 ? need / g.from : 1);
    }
    c.budget = (Cents)std::llround(sum * (.9 + .25 * d.One()) / 50) * 5000; if (c.budget <= 0) return false;
    c.hours = k.hours > 0 ? std::round(k.hours * (.7 + .3 * worst)) : 0; c.reputation = k.reputation; c.late = c.budget / 10000 * 100; c.closes = hour + 6 + std::floor(d.One() * 18);
    std::vector<const Firm*> who; for (const Firm& f : firms) who.push_back(&f);
    for (size_t want = std::min(who.size(), 1 + d.Of(4)); want-- > 0;) { const size_t i = d.Of(who.size()); const Firm& f = *who[i]; c.rivals.push_back({ f.name, (Cents)std::llround((double)c.budget * (f.low + (f.high - f.low) * d.One()) / 5000) * 5000, f.reputation }); who.erase(who.begin() + (int64_t)i); }
    *out = c; return true;
}
double Web::Material(const Contract& c) const {
    double sum = 0; const size_t at = c.id.rfind(':'); const std::string id = at == std::string::npos ? "" : c.id.substr(at + 1);
    for (const JobKind& k : jobs) if (k.id == id) for (const Goal& g : c.goals) for (const JobGoal& j : k.goals) if (j.metric == g.metric) sum += g.need * j.material;
    return sum;
}
}

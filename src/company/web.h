// The company's internet, out of every mod's web.toml: sites, the banks behind them, categories of goods, contractors and the
// kinds of work that go out for bids. A site only says what it is and what it looks like; src/browser.cpp draws it.
#pragma once
#include "company.h"

namespace economy {
struct Site {
    std::string address, title, slogan, kind, bank, text, mod;     // kind: shop, used, rental, bank, bids, loose, finance (all banks in one), page, or own: a code mod draws it
    std::vector<std::string> sells;                                // categories; none: all
    std::string page, panel, ink, muted, accent, on_accent, head, on_head, font;       // "#rrggbb"; font: plain, heavy or typed
    double round = 4; bool marked = false;                         // bookmarked from the start
};
struct Category { std::string id, title, sort; std::vector<std::string> items, words; bool rest = false; };      // sort: vehicle, trailer, attachment, piece. rest: of that sort, what fits nowhere else
struct Firm { std::string name; double reputation = 0, low = .7, high = 1; };              // what part of a budget they ask
struct JobGoal { std::string metric, text; double from = 1, to = 1, step = 1, each = 0, material = 0; };       // each: dollars the client pays for one; material: what one costs to build
struct JobKind {
    std::string id, name, client, text, building;                  // building: only where one of that name stands
    double base = 0, hours = 0, needs = 0, reputation = 1, weight = .4; std::vector<std::string> maps, mods; std::vector<JobGoal> goals;       // mods: those it cannot be done without
};
struct Loose { std::string id, title, about, look; double price = 0; };       // material sold by the m3 and tipped where one wants it. id: the game's own name. look: sand, gravel, clay or dirt
struct Built { std::string metric; double each = 0; };            // what one of something that stands on a piece of land adds to its price, in dollars
struct Used { std::string id, item; Cents price = 0, upkeep = 0; double part = 1; };
struct Ware { std::string id, title, sort; Cents price = 0; };     // as the catalog has it

struct Dice { uint64_t s; explicit Dice(uint64_t seed) : s(seed) {} uint64_t Next(); double One() { return (double)(Next() >> 11) / 9007199254740992.0; } size_t Of(size_t n) { return n ? (size_t)(Next() % n) : 0; } };
uint64_t Seed(const std::string& text, uint64_t n);

class Web {
public:
    std::vector<Site> sites; std::vector<Bank> banks; std::vector<Category> categories; std::vector<Firm> firms; std::vector<JobKind> jobs; std::vector<Loose> loose; std::vector<Buyer> buyers; std::vector<Built> built;
    std::map<std::string, std::string> placed;                     // item: category, from [place]
    void Read(const Data& d, const std::string& mod, std::vector<std::string>* wrong);         // a later file replaces what has the same address or id
    const Site* Find(const std::string& address) const;
    const Category* Of(const Ware& w) const;                       // the one it belongs in: placed, then its item, a word in its name, then the rest of its sort
    bool Sells(const Site& s, const Ware& w) const;
    // The used machines of a day: the same for the same company and day, whatever is loaded again
    std::vector<Used> Yard(const std::vector<Ware>& all, const std::string& company, int day, int most = 8) const;
    bool Make(const JobKind& k, uint64_t n, const std::string& map, double hour, Contract* out) const;       // a piece of work with a budget and rivals
    double Each(const std::string& metric) const;                  // what one of it is worth where it stands: by [[built]], else what a job says its material costs. 0: nobody says
    double Material(const Contract& c) const;                      // dollars, roughly
};
}

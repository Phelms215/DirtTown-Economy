// Land: whole maps the company owns, has put up for sale, or has sold. Each is known by its map. Nothing here touches a map or its saves: only who
// owns it changes. Of prices only what was really paid is kept. What a piece of land is worth is worked out anew each time, from its size, from what
// was found in its ground, from what was built on it, and from a market that hangs on the company's name and hours alone.
#pragma once
#include "data.h"
#include <cstdint>
#include <set>

namespace economy {
using Cents = int64_t;
struct Entry; class Company; class Web;
// What stands on it, as it was when the map was last open. by "count": so many of what a mod counts for contracts. by "mod": what that mod says all of its
// own is worth, in dollars, and `covers` the counts that are in there already. by "was": so many were there before the company, as a road that came with the map. Nobody pays for those
struct Part { std::string by, id, covers; double n = 0; };
struct Holding {
    std::string map, how, state = "owned";                         // how: founded or bought. state: owned, for sale, sold. A word of a newer version is kept, and counts as owned
    int deal = 0;                                                  // a number for each time it came to the company: money for it moves once
    Cents paid = 0, got = 0; double at = 0, left = 0;              // the hours it was bought and sold at
    double asked = 0; int asks = 0;                                // the hour it was last put up for sale, and how often it was
    double m2 = 0;                                                 // 0: nobody knows
    std::vector<Part> parts;
    bool Mine() const { return state != "sold"; }
    bool ForSale() const { return state == "for sale"; }
};
class Estate {
public:
    std::vector<Holding> all;
    const Holding* Find(const std::string& map) const { for (const Holding& l : all) if (l.map == map) return &l; return nullptr; }
    Holding* Get(const std::string& map) { for (Holding& l : all) if (l.map == map) return &l; return nullptr; }
    bool Owns(const std::string& map) const { const Holding* l = Find(map); return l && l->Mine(); }
    int Next(const std::set<std::string>& done) const;             // the number of the next deal
    void Give(const std::string& map, double hour, std::set<std::string>* done);      // it is the company's from the start
    bool Stands(const std::string& map, const Part& p);            // on land the company owns. Below 0: it cannot be told now, and what was known stays. True: that is news
    bool Stood(const std::string& map, const std::string& metric, double n);      // the first look at the land: what is there is not the company's work. Later looks change nothing
    // A map that was only known by its title is open for the first time, and now has its real name. alone: no other map has that title
    bool Arrive(const std::string& map, const std::string& guess, bool alone, std::set<std::string>* done);
    void Save(Data* d) const; void Load(const Data& d);
    // A file without a word about land: of before there was any, and then the home map is the company's. Or an older version of the mod has written it, and
    // dropped the list: then what was bought and sold is made out again from the names of the payments, which every version keeps
    void Mend(const std::string& home, double hour, std::set<std::string>* done, const std::vector<Entry>& ledger);
};
struct Worth { double market = 1; Cents size = 0, ground = 0, built = 0, all = 0; };      // size and ground with the market in them already
struct Bidder { int no = 0; std::string name; double from = 0, until = 0; Cents price = 0; };      // somebody wants it: since and until which hour
struct Lode { std::string name; double tons = 0; bool prized = false; };

double M2Of(const std::string& size);                              // of a map, as the start screen words it: "768 m", "1.5 by 2 km". 0: it says nothing we know
std::string SizeText(double m2);                                   // "59 ha"
std::string LandKey(const std::string& id, const std::string& guess, uint64_t workshop, bool alone, const Company& c);      // what a map on the list goes by here. id: as far as it is known
bool SameLand(const std::string& a, const std::string& b);         // also when one of them is still a guess by the title
std::vector<Lode> InGround(const Company& c, const std::string& map);      // what was found there, the dearest first. Nothing: nobody has looked yet
Worth ValueOf(const Company& c, const Web& w, const std::string& map, double m2, double hour);      // m2: for one that the company does not have yet
int LandTrend(const Company& c, const std::string& map);           // over the next two days of work: -1, 0, 1
std::string Keeps(const Company& c, const std::string& map);       // why it cannot be handed over now, in one sentence. "" when it can
bool BuyLand(Company& c, const Web& w, const std::string& map, double m2, std::string* why);
bool Offer(Company& c, const std::string& map, std::string* why);  // puts it up for sale
bool TakeOff(Company& c, const std::string& map);
std::vector<Bidder> Bidders(const Company& c, const Web& w, const std::string& map, double hour);      // who wants it now, the best price first. The same whenever it is asked, so loading anything again brings nobody else
bool SellLand(Company& c, const Web& w, const std::string& map, int bidder, std::string* why);
}

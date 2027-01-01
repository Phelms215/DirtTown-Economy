// What is sold at the edge of the map. Each material, and each thing another mod sells there, has a demand: it drifts slowly by itself, falls when the
// player brings a lot of the same, and comes back over some hours of work. The drift hangs on the company's name and its hours alone, so loading a save changes nothing.
#pragma once
#include "data.h"
#include <cstdint>
#include <map>
#include <set>

namespace economy {
using Cents = int64_t;
struct Portion { std::string good; double amount = 0; };            // t of a material, or how many of a thing
struct Good { std::string id, name, one = "t", many = "t", look = "dirt"; double price = 0, left = 0, at = 0, fixed = 0, top = 0; std::map<std::string, double> maps; };      // price: the game's own, dollars for a t. left: what the last loads still weigh on the price, as of the hour `at`. fixed: demand as a mod set it. top: what a shop sells it for, and nobody here pays that much, 0 for none. maps: t lying on each map one has been to
struct Buyer { std::string name, text; std::vector<std::string> wants; };      // a client for loads, from a mod's web.toml
std::string Spoken(const std::string& material);                    // as a person says it: "rusty_ore" is iron ore
std::string Figure(double n);                                       // "24", "7.5"
double Drift(const std::string& key, const std::string& id, double hour, double low, double high, double swing);      // a price that wanders slowly, by the company and its hours alone. swing: hours from one turn to the next
std::string Amount(const Good& g, double n);                        // "24 t", "7.5 t", "1 bale", "18 bales"

class Market {
public:
    static constexpr double LESS = .1, LOW = .8, HIGH = 1.25, SWING = 16, HALF = 10;      // what the buyer at the edge takes off; how far demand drifts by itself, and the hours from one turn to the next; hours until half of a fall is made good
    std::string key;                                               // whose market it is. Not in the file
    double next = 0;                                               // the hour from which the next buyer may come up
    const std::map<std::string, Good>& Goods() const { return goods; }
    const Good* Find(const std::string& id) const { const auto i = goods.find(id); return i == goods.end() ? nullptr : &i->second; }
    Good& Know(const std::string& id, double price);               // it exists, and this is what the game gives. Below 0: leave the price
    void Top(const std::string& id, double dollars) { Know(id, -1).top = dollars > 0 ? dollars : 0; }
    void Name(const std::string& id, const std::string& name, const std::string& one, const std::string& many);
    bool Lies(const std::string& map, const std::map<std::string, double>& tons);      // what a look over the whole map found. True: that is news
    double Demand(const std::string& id, double hour) const;       // 1: the game's own price
    Cents Each(const std::string& id, double hour) const;          // for one t or thing, today
    int Trend(const std::string& id, double hour) const;           // over the next eight hours: -1, 0, 1
    void Sold(const std::string& id, double amount, double hour);
    void Set(const std::string& id, double demand, double hour);   // it stays so until it is set again; 0 and less: on its own. Loads still lower it
    void Save(Data* d) const; void Load(const Data& d);
private:
    double Own(const std::string& id, double hour) const, Left(const Good& g, double hour) const;
    std::map<std::string, Good> goods;
};
}

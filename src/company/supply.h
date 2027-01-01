// What a load at the edge of the map brings, and the contracts of clients who want many loads of one thing. Both are the company's: see Ask, Ship and Want there
#pragma once
#include "company.h"
#include <functional>

namespace economy {
inline const char* const SUPPLY = "economy.supply";                // what such a contract's one goal counts
Cents Sum(const std::vector<Lot>& lots);
std::string EachText(Cents c);                                     // of one t: "$178", "$14.85"
std::string WantName(const Good& g, double n);                     // "400 t of iron ore", "30 bales of hay"
// A client for what lies on a map one can get to. open: that map is there. taken: goods somebody wants already
bool MakeWant(const Market& m, const std::vector<Buyer>& buyers, uint64_t n, double hour, double reputation, const std::function<bool(const std::string& map)>& open, const std::set<std::string>& taken, Contract* out);
struct Prompt { std::string title, state, first, second, hint; bool deliver = false; };
std::string Told(const Company& c, const std::vector<Lot>& lots);      // afterwards, as they were shipped
Prompt Say(const Company& c, const std::vector<Lot>& lots, bool onward);      // the card at the edge. onward: there is another map to go to
}

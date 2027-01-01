#include "standing.h"
#include <algorithm>
#include <cmath>

namespace economy {
double Percent(const Contract& c) {
    if (c.stage == Stage::done) return 100; if (c.goals.empty() || (c.stage != Stage::active && c.stage != Stage::failed)) return 0; double sum = 0; bool all = true;
    for (const Goal& g : c.goals) { const bool met = g.Met(); all &= met; sum += met ? 1 : g.most || !(g.need > 0) ? 0 : std::clamp(g.have / g.need, 0., 1.); }
    return all ? 100 : std::min(99.9, 100 * sum / (double)c.goals.size());
}
std::vector<Change> Standing::Step(const std::vector<Contract>& all) {
    std::vector<Change> out; std::set<std::string> here;
    for (const Contract& c : all) {
        here.insert(c.id); const int p = (int)std::floor(Percent(c)); const auto i = last.find(c.id); const bool fresh = i == last.end(); if (!fresh && i->second.was.stage == c.stage && i->second.percent == p) continue;
        out.push_back({ c, fresh ? c.stage : i->second.was.stage, fresh, false }); last[c.id] = { c, p };
    }
    for (auto i = last.begin(); i != last.end();) if (here.count(i->first)) ++i; else { out.push_back({ i->second.was, i->second.was.stage, false, true }); i = last.erase(i); } return out;
}
}

#include "../src/company/web.h"
#include "../src/company/file.h"
#include "check.h"
#include <algorithm>
using namespace economy;
static const char* FILE_ = R"(
[[site]]
address = "Tools.dirt"
title = "Tools"
kind = "shop"
sells = ["electric"]
[[site]]
address = "bad address"
title = "x"
[[site]]
address = "odd.dirt"
title = "Odd"
kind = "casino"
[[bank]]
id = "a"
savings = 0.05
[[bank]]
id = "wild"
rate = 90
[[category]]
id = "electric"
title = "Electrical"
words = ["Wire"]
items = ["pole"]
[[category]]
id = "other"
title = "Other"
sort = "piece"
rest = true
[place]
odd_thing = "electric"
[[contractor]]
name = "One"
[[contractor]]
name = "Two"
reputation = 10
[[job]]
id = "curb"
name = "Curbs"
base = 500
hours = 8
[[job_goal]]
job = "curb"
metric = "curb"
text = "Metres of curb"
from = 3
to = 9
step = 3
each = 400
material = 100
)";
int main() {
    Data d; std::string why; Web w; std::vector<std::string> bad; Check("it reads", Parse(FILE_, &d, &why)); w.Read(d, "m", &bad);
    Check("what is wrong is left out and told", bad.size() == 3 && w.sites.size() == 1 && w.banks.size() == 1); Check("an address has no case", w.Find("TOOLS.dirt") && !w.Find("x"));
    w.Read(d, "m2", nullptr); Check("the same again replaces", w.sites.size() == 1 && w.jobs.size() == 1 && w.firms.size() == 2 && w.sites[0].mod == "m2");
    const Ware wire{ "reels", "Big wire", "piece", 100 }, pole{ "pole", "P", "piece", 1 }, cone{ "cone", "Cone", "piece", 1 }, odd{ "odd_thing", "?", "piece", 1 }, car{ "car", "Car", "vehicle", 5000000 };
    Check("by word, item, place, and the rest", w.Of(wire)->id == "electric" && w.Of(pole)->id == "electric" && w.Of(odd)->id == "electric" && w.Of(cone)->id == "other" && !w.Of(car));
    Check("a shop sells its own", w.Sells(w.sites[0], wire) && !w.Sells(w.sites[0], cone) && !w.Sells(w.sites[0], car));
    std::vector<Ware> all; for (int i = 0; i < 30; i++) all.push_back({ "m" + std::to_string(i), "M", i % 3 ? "vehicle" : "piece", 1000000 });
    const auto a = w.Yard(all, "Co", 4), b = w.Yard(all, "Co", 5), c = w.Yard(all, "Co", 6);
    Check("used machines stay two days", a.size() == 8 && a[0].id == b[0].id && a[3].price == b[3].price && c[0].id != a[0].id);
    Check("cheaper, and they cost upkeep", std::all_of(a.begin(), a.end(), [](const Used& u) { return u.price < 810000 && u.price > 440000 && u.upkeep > 0; }));
    bool sane = true, vary = false; Cents first = 0;
    for (uint64_t n = 1; n < 200; n++) {
        Contract k; sane &= w.Make(w.jobs[0], n, "home", 10, &k) && k.goals[0].fresh && (k.goals[0].need == 3 || k.goals[0].need == 6 || k.goals[0].need == 9) && k.budget > 100000 && k.closes > 15 && !k.rivals.empty() && k.rivals.size() <= 2 && w.Material(k) == k.goals[0].need * 100;
        for (const Rival& r : k.rivals) sane &= r.price > 0 && r.price <= k.budget; if (n == 1) first = k.budget; vary |= k.budget != first;
    }
    Check("work out for bids makes sense", sane && vary);
    Data real; std::string t; Web r; bad.clear();
    Check("our own file reads", ReadFile("mod/economy.web.toml", &t) && Parse(t, &real, &why)); r.Read(real, "economy", &bad);
    for (const std::string& s : bad) printf("%s\n", s.c_str());
    Check("and nothing in it is wrong", bad.empty() && r.banks.size() == 3 && r.sites.size() == 11 && r.loose.size() == 5);
    for (const Site& s : r.sites) { for (const std::string& c2 : s.sells) if (std::none_of(r.categories.begin(), r.categories.end(), [&](const Category& x) { return x.id == c2; })) { printf("%s: %s\n", s.address.c_str(), c2.c_str()); Check("a shop's category exists", false); } }
    for (const char* s : { "vehicle", "trailer", "attachment", "piece" }) { const Ware x{ "zzz", "zzz", s, 100000 }; Check("everything is sold somewhere", std::any_of(r.sites.begin(), r.sites.end(), [&](const Site& q) { return q.kind == "shop" && r.Sells(q, x); })); }
    return Done();
}

// Work that needs a mod the player does not have: not offered for bids, not signed, and the player is told which
#include "../src/company/file.h"
#include "../src/company/web.h"
#include "check.h"
#include <filesystem>
using namespace economy;
int main() {
    std::string why; Check("names of mods", Plain("Concrete & Asphalt") == Plain("concrete_and_asphalt") && Plain("Power") != Plain("Planner"));
    Contract k; k.id = "k"; k.name = "Pads"; k.map = "valley"; k.pays = 100; k.advance = 100; k.mods = { "Power", "Concrete & Asphalt" }; k.goals = { { "poles", "Poles standing", 3 } };
    Company c; c.Found("A", "valley", 0); c.Offer(k);
    Check("both are named", c.Lacks(k) == "the mods Power, Concrete & Asphalt"); Check("it cannot be signed", !c.Accept("k", &why) && why == "It needs the mods Power, Concrete & Asphalt" && c.Money() == 0 && !c.Active("valley"));
    c.Here({ "Power" }, { "poles" }); Check("one is left", c.Lacks(k) == "the mod Concrete & Asphalt" && !c.Accept("k", &why));
    c.Here({ "power", "Concrete and Asphalt" }, {}); Check("a goal nobody can count", !c.Accept("k", &why) && why.find("Poles standing") != std::string::npos && why.find("poles") == std::string::npos);
    c.Here({ "power", "Concrete and Asphalt" }, { "poles" }); Company r; Check("the needs are kept with it", r.Load(c.Save(), &why) && r.Contracts()[0].mods.size() == 2 && !r.Lacks(r.Contracts()[0]).empty());
    Check("with all of them it is signed", c.Accept("k", &why) && c.Active("valley")); c.Here({}, {}); Check("work under way tells it as well", !c.Lacks(*c.Active("valley")).empty());

    Contract b = k; b.id = "b"; b.budget = 100000; b.closes = 5; Company d; d.Found("B", "valley", 0); Check("not put out for bids", !d.Tender(b) && d.Contracts().empty());
    d.Here({ "Power", "Concrete & Asphalt" }, { "poles" }); Check("with them it is", d.Tender(b)); d.Here({ "Power" }, { "poles" }); Check("no bid once a mod is gone", !d.Bid("b", 90000, &why));
    Check("work nobody asked for goes when its mod does", d.Contracts().empty());
    Company e; e.Here({ "Power", "Concrete & Asphalt" }, {}, false); e.Found("C", "valley", 0); Check("on the start screen no mod has said yet what it counts", e.Lacks(k).empty() && e.Tender(b)); e.Bid("b", 90000, &why); e.Here({ "Power", "Concrete & Asphalt" }, {}); Check("a bid that is in stays, and tells", e.Contracts().size() == 1 && !e.Lacks(e.Contracts()[0]).empty());
    Data f; Web w; std::vector<std::string> bad; Check("a job file names its mods", Parse("[[job]]\nid = \"j\"\nname = \"J\"\nbase = 100\nmods = [\"Power\"]\n[[job_goal]]\njob = \"j\"\nmetric = \"poles\"\ntext = \"Poles\"\n", &f, &why)); w.Read(f, "m", &bad);
    Contract j; Check("and the work it makes has them", bad.empty() && w.Make(w.jobs[0], 1, "valley", 0, &j) && j.mods == std::vector<std::string>{ "Power" });

    int n = 0; for (const auto& e : std::filesystem::directory_iterator("mod/contracts")) {      // ours
        std::string t; Data x; Contract o; const bool ok = ReadFile(e.path().string(), &t) && Parse(t, &x, &why) && ReadContract(x, &o, &why); if (!ok) printf("%s: %s\n", e.path().c_str(), why.c_str()); n++;
        Check("our contracts read, and name their mods", ok && !o.mods.empty() && !Company().Lacks(o).empty());
    }
    Check("there is one, none of a flood or a storm", n == 1); return Done();
}

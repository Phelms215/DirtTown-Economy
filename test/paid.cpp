// An older save is loaded again: the game does its jobs and sells its ore a second time, the company is paid once
#include "../src/company/company.h"
#include "check.h"
using namespace economy;
int main() {
    std::string why;
    const std::vector<Task> valley{ { 3, "swamp", 500000 }, { 15, "swamp", 500000 }, { 4, "beach", 1500000 }, { 4, "beach", 1500000 } };
    const auto keys = TaskKeys(valley);
    Check("jobs of one name are told apart", keys.size() == 4 && keys[0] != keys[1] && keys[2] != keys[3]);
    auto more = valley; more.insert(more.begin(), Task{ 1, "new one", 100 });
    const auto later = TaskKeys(more); Check("and keep their name when the map gets another", later[1] == keys[0] && later[4] == keys[3]);

    Company c; c.Found("Dirt & Sons", "valley", 1000);
    Check("a job is paid", c.PayTask("w1", keys[0], 500000, "valley") && c.Money() == 501000);
    Check("not again from an older save", !c.PayTask("w1", keys[0], 500000, "valley") && c.Money() == 501000);
    Check("another job of the same pay is", c.PayTask("w1", keys[1], 500000, "valley") && c.Money() == 1001000);
    Check("so is the same job when the map was started again", c.PayTask("w2", keys[0], 500000, "valley") && c.Money() == 1501000);
    Company again; Check("it is still known tomorrow", again.Load(c.Save(), &why) && again.Save() == c.Save() && !again.PayTask("w1", keys[1], 500000, "valley") && again.Money() == 1501000);

    c.Settled("w3", { keys[2] }, 0); Check("what a save shows as done was paid", !c.PayTask("w3", keys[2], 1500000, "valley") && c.PayTask("w3", keys[3], 1500000, "valley"));

    // ore
    Company o; o.Found("Ore", "valley", 0); Cents sold = 0;
    Check("ore sold is paid", o.PaySold("w", &sold, 30000, "valley") == 30000 && o.PaySold("w", &sold, 20000, "valley") == 20000 && o.Money() == 50000 && sold == 50000);
    Cents old = 10000;                                             // the save from when 100 dollars were sold
    Check("the same ore again is not", o.PaySold("w", &old, 40000, "valley") == 0 && o.Money() == 50000 && old == 50000);
    Check("the next load is", o.PaySold("w", &old, 7000, "valley") == 7000 && o.Money() == 57000);
    old = 50000; Check("of a load that is half new, half is", o.PaySold("w", &old, 10000, "valley") == 3000 && o.Money() == 60000);
    Company r; Check("that reads back too", r.Load(o.Save(), &why) && r.Save() == o.Save()); old = 0; Check("and holds", r.PaySold("w", &old, 60000, "valley") == 0);
    Cents fresh = 0; Check("a new start of the map sells anew", r.PaySold("x", &fresh, 100, "valley") == 100);
    r.Settled("y", {}, 900); fresh = 900; Check("a save that sold before the company had it", r.PaySold("y", &fresh, 100, "valley") == 100);
    return Done();
}

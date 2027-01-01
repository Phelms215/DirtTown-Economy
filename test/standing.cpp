// How contracts stand, as other mods are told
#include "../src/company/standing.h"
#include "check.h"
#include <cmath>
using namespace economy;
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
int main() {
    Company c; c.Found("F", "home", 100000); std::string why; Contract k; k.id = "k"; k.name = "K"; k.map = "valley"; k.goals = { { "a", "A", 100 }, { "b", "B", 10 }, { "broken", "Broken", 0, 0, true } }; c.Offer(k); auto At = [&]() -> const Contract& { return c.Contracts()[0]; };
    Standing s; s.Start(c.Contracts()); Check("what is there is no news", s.Step(c.Contracts()).empty()); Check("on offer: nothing done", Percent(At()) == 0);
    c.Accept("k", &why); auto n = s.Step(c.Contracts()); Check("signed", n.size() == 1 && n[0].now.stage == Stage::active && n[0].before == Stage::offered && !n[0].fresh && !n[0].gone && Percent(At()) == 0); Check("said once", s.Step(c.Contracts()).empty());
    c.Measure("valley", "a", 50); Check("half of one in three", Near(Percent(At()), 100. / 6) && s.Step(c.Contracts()).size() == 1); c.Measure("valley", "a", 50.1); Check("the same whole percent", s.Step(c.Contracts()).empty()); c.Measure("home", "a", 90); Check("another map does not count", Near(Percent(At()), 50.1 / 3));
    c.Measure("valley", "a", 500); c.Measure("valley", "b", 9.9999); c.Measure("valley", "broken", 0); Check("not all there yet", Percent(At()) < 100 && !At().Ready()); c.Measure("valley", "b", 10); Check("all there", Percent(At()) == 100 && At().Ready()); c.Measure("valley", "b", -1); Check("not known is not done", Percent(At()) < 67); c.Measure("valley", "b", 12); s.Step(c.Contracts());
    c.Finish("k", &why); n = s.Step(c.Contracts()); Check("handed over", n.size() == 1 && n[0].now.stage == Stage::done && n[0].before == Stage::active && Percent(At()) == 100);
    Contract l = k; l.id = "l"; l.map = "home"; c.Offer(l); n = s.Step(c.Contracts()); Check("a new one", n.size() == 1 && n[0].fresh && n[0].now.id == "l"); c.Accept("l", &why); c.Measure("home", "a", 100); c.Measure("home", "broken", 2); s.Step(c.Contracts()); c.GiveUp("l"); n = s.Step(c.Contracts()); Check("given up, with what it had", n.size() == 1 && n[0].now.stage == Stage::failed && Near(Percent(n[0].now), 100. / 3));
    Contract t = k; t.id = "t"; t.budget = 1000; t.closes = 5; c.Tender(t); s.Step(c.Contracts()); c.Pass("home", 6); n = s.Step(c.Contracts()); Check("nobody asked for it, and it is off the list", n.size() == 1 && n[0].gone && n[0].now.id == "t" && n[0].before == Stage::tender); Check("after that nothing", s.Step(c.Contracts()).empty());
    Company d; Check("the same after loading", d.Load(c.Save(), &why) && s.Step(d.Contracts()).empty()); return Done();
}

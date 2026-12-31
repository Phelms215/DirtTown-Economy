#include "../src/company/heap.h"
#include "check.h"
#include <cmath>
#include <map>
using namespace economy;
struct Field : Land {
    double slope = 0; int sets = 0; std::map<std::pair<int, int>, std::vector<Sheet>> cells;
    std::vector<Sheet>& At(double x, double z) { auto& c = cells[{ (int)std::floor(x / cell), (int)std::floor(z / cell) }]; if (c.empty()) c = { { 1, 0, 2 }, { 2, 1, .2f }, {}, {} }; return c; }
    bool Get(double x, double z, Sheet out[4], float* base) override { if (std::fabs(x) > 60) return false; const auto& c = At(x, z); for (int i = 0; i < 4; i++) out[i] = c[(size_t)i]; *base = (float)(100 + slope * x); return true; }
    bool Set(double x, double z, const Sheet in[4]) override { sets++; At(x, z).assign(in, in + 4); return true; }
    double Volume(int m) { double v = 0; for (const auto& [k, c] : cells) for (const Sheet& l : c) if (l.material == m) v += l.thick * cell * cell; return v; }
    double High(double x, double z) { double h = 0; for (const Sheet& l : At(x, z)) h += l.thick; return h - 2.2; }
};
static double Pour(Land& f, double x, double z, double m3, int steps, const std::function<bool(double, double)>& shut = {}) { double there = 0; for (int i = 0; i < steps; i++) there += Tip(f, x, z, 5, there, m3 / steps, shut); return there; }
int main() {
    for (const double m3 : { 1., 40., 200. }) { Field f; const double got = Pour(f, 3, 4, m3, (int)(PourSeconds(m3) * 10)); Check("all of it is on the ground", std::fabs(got - m3) < m3 * 1e-3 && std::fabs(f.Volume(5) - m3) < m3 * 1e-3);
        Check("it is as high and as wide as was said", std::fabs(f.High(3, 4) - HeapHeight(m3)) < .25 && f.High(3 + HeapRadius(m3) + .6, 4) < 1e-4 && f.High(3 + HeapRadius(m3) - .6, 4) > .05); Check("what was there stays below it", std::fabs(f.At(3, 4)[0].thick - 2) < 1e-6 && f.At(3, 4)[1].material == 2 && f.At(3, 4)[1].extra == 0); }
    { Field f; f.slope = .3; Check("on a slope as well", std::fabs(Pour(f, 0, 0, 60, 90) - 60) < .1 && std::fabs(f.Volume(5) - 60) < .1); }
    { Field f; const auto shut = [](double x, double) { return x > 1; }; const double got = Pour(f, 0, 0, 30, 60, shut); bool clear = true; for (const auto& [k, c] : f.cells) if (k.first * .25 + .125 > 1) for (const Sheet& l : c) clear &= l.material != 5; Check("nothing comes down on a machine beside it, and none is lost", clear && std::fabs(got - 30) < .1 && std::fabs(f.Volume(5) - 30) < .1); }
    { Field f; Check("nowhere to go: it says so", Pour(f, 0, 0, 5, 10, [](double, double) { return true; }) == 0 && Tip(f, 0, 0, -1, 0, 5, {}) == 0 && f.sets == 0); Check("at the edge of the map it stays on it", std::fabs(Pour(f, 59, 0, 20, 40) - 20) < .1); }
    { Field f; auto& c = f.At(.1, .1); c = { { 1, 0, 1 }, { 2, 0, .5f }, { 3, 0, .5f }, { 4, 0, .2f } }; Tip(f, .125, .125, 5, 0, .5, {}); Check("a cell with four layers takes it too", f.At(.1, .1)[3].material == 5 && std::fabs(f.At(.1, .1)[0].thick - 1.5) < 1e-6); }
    { Field f; f.slope = .2; Pour(f, 2, 1, 9, 5); const double r = HeapReach(80), had = Lying(f, 0, 0, 5, r); double there = 0; for (int i = 0; i < 40; i++) there += Tip(f, 0, 0, 5, there, 1, {}); Check("what has come can be measured, beside what lay there", std::fabs(had - 9) < .01 && std::fabs(Lying(f, 0, 0, 5, r) - had - there) < .05); }
    Check("more takes longer, none is instant", PourSeconds(1) > 2 && PourSeconds(200) > 3 * PourSeconds(20) && PourSeconds(200) < 40); return Done();
}

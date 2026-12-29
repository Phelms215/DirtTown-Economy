#include "../src/company/bed.h"
#include "check.h"
#include <cmath>
#define CHECK(x) Check(#x, x)
using namespace economy;
int main() {
    const std::vector<std::string> here = { "dirt", "sand", "rusty_ore", "gravel" }, there = { "gravel", "dirt", "clay", "sand" };
    auto Name = [&](int m) { return here[(size_t)m]; }; auto At = [](const std::vector<std::string>& v) { return [&v](const std::string& n) { for (size_t i = 0; i < v.size(); i++) if (v[i] == n) return (int)i; return -1; }; };
    Bed b; b.nx = 20; b.nz = 40; b.cell = .02; b.cells.resize(800); for (int i = 0; i < 800; i++) if (i % 40 > 3) { BedCell& c = b.cells[(size_t)i]; c.mat[0] = 1; c.thick[0] = .3f + .001f * (float)(i % 7); c.mat[1] = (uint8_t)(3 | 2 << 5); c.thick[1] = i % 40 > 30 ? .123456f : 0; }
    b.dust = { 0, .004, 0, 0 };
    Data d; Write(b, Name, &d.Add("bed")); Data e; std::string why; std::vector<std::string> lost; Bed c;
    CHECK(Parse(Write(d), &e, &why)); const Table* t = e.One("bed"); CHECK(t); CHECK(Read(*t, At(there), 1, &c, &lost, &why)); CHECK(lost.empty());
    CHECK(std::fabs(Volume(b) - Volume(c)) < Volume(b) * 1e-4); CHECK(c.cells[35].mat[0] == 3 && c.cells[35].mat[1] == (0 | 2 << 5)); CHECK(c.cells[0].thick[0] == 0); CHECK(std::fabs(c.cells[35].thick[1] - .12346f) < 1e-5); CHECK(c.dust.size() == 4 && std::fabs(c.dust[3] - .004) < 1e-9);
    // a map that does not know the ore: it comes back as dirt, and that is said
    Bed o; o.nx = 1; o.nz = 2; o.cell = 1; o.cells.resize(2); o.cells[1].mat[0] = 2; o.cells[1].thick[0] = .5f; Table u; Write(o, Name, &u); CHECK(Read(u, At(there), 1, &c, &lost, &why)); CHECK(lost.size() == 1 && lost[0] == "rusty_ore"); CHECK(c.cells[1].mat[0] == 1 && std::fabs(Volume(c) - .5) < 1e-6);
    // an empty one
    Bed n; n.nx = 3; n.nz = 3; n.cell = 1; n.cells.resize(9); Table z; Write(n, Name, &z); CHECK(z.Text("cells") == "9*-"); CHECK(Read(z, At(there), 1, &c, nullptr, &why) && Volume(c) == 0);
    // spoiled ones are refused, not guessed at
    for (const char* bad : { "", "8*-", "10*-", "9*b100", "9*a", "x", "9a100", "9*a100:9", "0*-", "9*a1b1a1b1a1", "-1*-" }) { Table s = u; s.Set("nx", 3).Set("nz", 3).Set("cells", bad); CHECK(!Read(s, At(there), 1, &c, nullptr, &why)); }
    return Done();
}

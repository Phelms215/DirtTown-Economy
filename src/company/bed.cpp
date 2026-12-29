#include "bed.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace economy {
double Volume(const Bed& b) { double m = 0, d = 0; for (const BedCell& c : b.cells) for (float t : c.thick) m += t; for (double v : b.dust) d += v; return m * b.cell + d; }
// "12*a1520b300,,a90:2": twelve cells with 15.20 mm of a and 3 mm of b on it, an empty one, one whose a is in state 2
void Write(const Bed& b, const std::function<std::string(int)>& name, Table* out) {
    std::vector<int> used; auto Letter = [&](int m) { auto i = std::find(used.begin(), used.end(), m); if (i == used.end()) { used.push_back(m); return (char)('a' + used.size() - 1); } return (char)('a' + (i - used.begin())); };
    std::string all, was; int same = 0; auto Put = [&] { if (!same) return; if (!all.empty()) all += ","; if (same > 1) all += std::to_string(same) + "*"; all += was.empty() ? "-" : was; };
    for (const BedCell& c : b.cells) {
        std::string s; for (int i = 0; i < 4; i++) if (const long n = std::lround(c.thick[i] * 1e5); n > 0) { s += Letter(c.mat[i] & 31); s += std::to_string(n); if (c.mat[i] >> 5) s += ":" + std::to_string(c.mat[i] >> 5); }
        if (same && s == was) same++; else { Put(); was = s; same = 1; }
    }
    Put(); Array dust; for (size_t m = 0; m < b.dust.size(); m++) if (b.dust[m] > 1e-7) { dust.push_back(name((int)m)); dust.push_back(b.dust[m]); }
    Array names; for (int m : used) names.push_back(name(m));
    out->Set("nx", b.nx).Set("nz", b.nz).Set("cell", b.cell).Set("m3", Volume(b)).Set("materials", names).Set("cells", all); if (!dust.empty()) { Array n, v; for (size_t i = 0; i < dust.size(); i += 2) { n.push_back(dust[i]); v.push_back(dust[i + 1]); } out->Set("dust", n).Set("dust_m3", v); }
}
bool Read(const Table& t, const std::function<int(const std::string&)>& number, int instead, Bed* out, std::vector<std::string>* lost, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = w; return false; };
    *out = {}; out->nx = (int)t.Number("nx"); out->nz = (int)t.Number("nz"); out->cell = t.Number("cell"); if (out->nx <= 0 || out->nz <= 0 || out->nx > 512 || out->nz > 512) return no("its size makes no sense");
    auto Of = [&](const std::string& n) { int m = number(n); if (m < 0) { m = instead; if (lost && std::find(lost->begin(), lost->end(), n) == lost->end()) lost->push_back(n); } return m; };
    std::vector<int> mats; for (const std::string& n : t.Texts("materials")) mats.push_back(Of(n));
    const std::string s = t.Text("cells"); const char* p = s.c_str(); const size_t most = (size_t)out->nx * (size_t)out->nz;
    while (*p) {
        long times = 1; char* e; if (const long n = std::strtol(p, &e, 10); e != p) { if (*e != '*' || n < 1) return no("its cells cannot be read"); times = n; p = e + 1; }
        BedCell c; int k = 0; if (*p == '-') p++;
        else while (*p >= 'a' && *p <= 'z') {
            const size_t m = (size_t)(*p++ - 'a'); const long n = std::strtol(p, &e, 10); if (e == p || n < 0 || n > 10000000 || m >= mats.size() || k == 4) return no("its cells cannot be read"); p = e; long state = 0;
            if (*p == ':') { state = std::strtol(p + 1, &e, 10); if (e == p + 1 || state < 0 || state > 7) return no("its cells cannot be read"); p = e; }
            if (mats[m] < 0) continue; if (mats[m] > 31) return no("its materials cannot be numbered"); c.mat[k] = (uint8_t)(mats[m] | state << 5); c.thick[k++] = (float)(n * 1e-5);
        }
        if (out->cells.size() + (size_t)times > most) return no("it has more cells than its size"); out->cells.insert(out->cells.end(), (size_t)times, c);
        if (*p == ',') p++; else if (*p) return no("its cells cannot be read");
    }
    if (out->cells.size() != most) return no("it has fewer cells than its size");
    const auto n = t.Texts("dust"); const auto v = t.Numbers("dust_m3"); for (size_t i = 0; i < n.size() && i < v.size(); i++) if (const int m = Of(n[i]); m >= 0 && v[i] > 0) { if (out->dust.size() <= (size_t)m) out->dust.resize((size_t)m + 1); out->dust[(size_t)m] += v[i]; }
    return true;
}
}

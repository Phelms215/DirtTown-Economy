#include "heap.h"
#include <algorithm>
#include <cmath>

namespace economy {
constexpr double PI = 3.14159265358979;
double HeapRadius(double m3) { return std::cbrt(3 * std::max(m3, 0.) / (PI * STEEP)); }
double HeapHeight(double m3) { return HeapRadius(m3) * STEEP; }
double HeapReach(double m3) { return (HeapRadius(m3) * 1.15 + .6) * 2; }
double PourSeconds(double m3) { return 2.5 + .12 * std::max(m3, 0.); }

double Lying(Land& land, double x, double z, int material, double r) {
    const double s = land.cell; double m3 = 0; Sheet in[4]; float base = 0;
    for (double a = std::floor((x - r) / s); a * s < x + r; a++) for (double b = std::floor((z - r) / s); b * s < z + r; b++) if (std::hypot((a + .5) * s - x, (b + .5) * s - z) <= r && land.Get((a + .5) * s, (b + .5) * s, in, &base)) for (const Sheet& l : in) if (l.material == material && l.thick > 0) m3 += (double)l.thick * s * s;
    return m3;
}
struct Column { double x, z, far_, high; Sheet in[4]; };
static double Add(Land& land, Column& c, int material, double by) {
    if (by <= 0) return 0; Sheet n[4]; int flags[4]; for (int i = 0; i < 4; i++) { n[i] = c.in[i]; flags[i] = n[i].extra; } flags[1] &= ~1;      // that one is grass
    int t = 3; while (t > 0 && n[t].thick <= 0) t--;
    if (n[t].thick > 0 && n[t].material != material) {
        if (t == 3) { n[1].thick += n[0].thick; for (int i = 0; i < 3; i++) n[i] = n[i + 1]; } else t++;      // no layer is free: the two lowest become one
        n[t].thick = 0;
    }
    n[t].material = material; const float was = n[t].thick; n[t].thick = (float)(was + by); const double got = (double)n[t].thick - was;
    for (int i = 0; i < 4; i++) n[i].extra = flags[i]; return land.Set(c.x, c.z, n) ? got : 0;
}
double Tip(Land& land, double x, double z, int material, double there, double m3, const std::function<bool(double, double)>& shut) {
    if (material < 0 || !(m3 > 0)) return 0; const double s = land.cell, area = s * s;
    for (double most = HeapReach(there + m3), r = most / 2; ; r = std::min(r * 1.4, most)) {      // on a slope, or beside a machine, it runs out further
        std::vector<Column> all;
        for (double a = std::floor((x - r) / s); a * s < x + r; a++) for (double b = std::floor((z - r) / s); b * s < z + r; b++) {
            Column c{}; c.x = (a + .5) * s; c.z = (b + .5) * s; c.far_ = std::hypot(c.x - x, c.z - z); float base = 0; if (c.far_ > r || (shut && shut(c.x, c.z)) || !land.Get(c.x, c.z, c.in, &base)) continue;
            c.high = base; for (const Sheet& l : c.in) c.high += l.thick; if (std::isfinite(c.high)) all.push_back(c);
        }
        if (all.empty()) return 0; const auto over = [&](const Column& c, double level) { return std::max(0., level - STEEP * c.far_ - c.high); };
        double lo = 1e18; for (const Column& c : all) lo = std::min(lo, c.high + STEEP * c.far_); double hi = lo + m3 / area;      // the level its point comes to
        for (int i = 0; i < 50; i++) { const double mid = (lo + hi) / 2; double takes = 0; for (const Column& c : all) if ((takes += over(c, mid) * area) > m3) break; (takes > m3 ? hi : lo) = mid; }
        if (r < most - 1e-9 && std::any_of(all.begin(), all.end(), [&](const Column& c) { return c.far_ > r - s * 1.5 && over(c, lo) > 0; })) continue;
        double laid = 0; for (Column& c : all) laid += Add(land, c, material, over(c, lo)) * area; return std::min(laid, m3);
    }
}
}

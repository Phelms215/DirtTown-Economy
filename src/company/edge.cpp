#include "edge.h"
#include <algorithm>
#include <cmath>

namespace economy {
constexpr double TURN = 6.283185307179586; constexpr int WAYS = 16;
void Edge::Open(Plot f) { field = std::move(f); out.clear(); stage = READY; calm = shown = held = away = 0; asked = -1; back = std::min(BACK, .4 * std::min(field.x1 - field.x0, field.z1 - field.z0)); }      // on a small map one never gets 40 m away from it
bool Edge::Outside(double x, double z) {
    auto In = [&](double a, double b) { return a >= field.x0 && b >= field.z0 && a < field.x1 && b < field.z1; };
    if (!In(x, z)) return true; if (field.has(x, z)) return false;
    const std::pair<int, int> at{ (int)std::floor(x / 4), (int)std::floor(z / 4) }; if (const auto k = out.find(at); k != out.end()) return k->second;
    bool open = false; for (int k = 0; k < 8 && !open; k++) { const double s = std::sin(k * TURN / 8), c = std::cos(k * TURN / 8); double r = 2; while (In(x + r * s, z + r * c) && !field.has(x + r * s, z + r * c)) r += 2; open = !In(x + r * s, z + r * c); }
    return out[at] = open;
}
double Edge::Away(double x, double z, double within) {
    if (!field.has || !(field.x1 > field.x0) || !(field.z1 > field.z0)) return within;
    if (Outside(x, z)) return 0; double best = within; const int n = std::max(2, (int)std::ceil(within / 5));
    auto Off = [&](double a, double b) { return a < field.x0 || b < field.z0 || a >= field.x1 || b >= field.z1 || !field.has(a, b); };
    for (int k = 0; k < WAYS; k++) {
        const double s = std::sin(k * TURN / WAYS), c = std::cos(k * TURN / WAYS); double on = 0;      // on: the last with ground
        for (int i = 1; i <= n && on < best; i++) {
            const double r = within * i / n; if (!Off(x + r * s, z + r * c)) { on = r; continue; } if (!Outside(x + r * s, z + r * c)) continue;
            double a = on, b = r; for (int h = 0; h < 7; h++) { const double m = (a + b) / 2; (Off(x + m * s, z + m * c) ? b : a) = m; } best = std::min(best, b); break;
        }
    }
    return best;
}
void Edge::Step(double seconds, double x, double z, double reach, double speed, bool free) {
    if (!field.has || !std::isfinite(x) || !std::isfinite(z)) return;
    const double lost = (stage == UP ? held : reach) + 2, within = stage == QUIET ? std::max(back, reach + 4) : lost;
    if (within != asked || std::hypot(x - was[0], z - was[1]) > .5) { away = Away(x, z, within); asked = within; was[0] = x; was[1] = z; }      // who stands still costs nothing
    if (stage == QUIET) { if (away >= within) { stage = READY; calm = 0; } return; }
    if (stage == UP) { shown += seconds; if (shown >= SHOWS || away >= lost) stage = QUIET; return; }
    calm = free && away <= reach && speed <= SLOW ? calm + seconds : 0; if (calm < .9) return;
    stage = UP; shown = 0; held = reach;
}

static void Own(const Plan& p, double x, double z, double* u, double* v) { const double dx = x - p.x, dz = z - p.z, s = std::sin(p.yaw), c = std::cos(p.yaw); *u = dx * c - dz * s; *v = dx * s + dz * c; }
static double From(const Plan& p, double x, double z) { double u, v; Own(p, x, z, &u, &v); return std::hypot(std::max({ p.e[0] - u, u - p.e[1], 0. }), std::max({ p.e[2] - v, v - p.e[3], 0. })); }
bool Covers(const Plan& p, double x, double z) { return From(p, x, z) <= 0; }
static void Corner(const Plan& p, int i, double* x, double* z) { const double u = p.e[i & 1], v = p.e[2 + (i >> 1)], s = std::sin(p.yaw), c = std::cos(p.yaw); *x = p.x + u * c + v * s; *z = p.z - u * s + v * c; }
static bool Apart(const Plan& a, const Plan& b) {                  // one of a's own sides has all of b beyond it
    double lo[2] = { 1e300, 1e300 }, hi[2] = { -1e300, -1e300 }; for (int i = 0; i < 4; i++) { double x, z, q[2]; Corner(b, i, &x, &z); Own(a, x, z, &q[0], &q[1]); for (int k = 0; k < 2; k++) { lo[k] = std::min(lo[k], q[k]); hi[k] = std::max(hi[k], q[k]); } }
    return lo[0] > a.e[1] || hi[0] < a.e[0] || lo[1] > a.e[3] || hi[1] < a.e[2];
}
double Gap(const Plan& a, const Plan& b) {
    if (!Apart(a, b) && !Apart(b, a)) return 0;
    double best = 1e300, x, z; for (int i = 0; i < 4; i++) { Corner(b, i, &x, &z); best = std::min(best, From(a, x, z)); Corner(a, i, &x, &z); best = std::min(best, From(b, x, z)); } return best;
}
bool Hitched(const Plan& puller, const Plan& trailer) {
    if (Gap(puller, trailer) > .5) return false; double u, v; Own(trailer, puller.x, puller.z, &u, &v); return v > trailer.e[3] - 1 || v < trailer.e[2] + 1;      // not side by side
}
double Edge::Ahead(double x, double z, double way, double most) { const double s = std::sin(way), c = std::cos(way); for (double r = 0; r < most; r += 2) if (Off(x + r * s, z + r * c)) return r; return most; }

static bool Over(Edge& edge, const Plan& p, double more, double u, double v) {      // a corner, or the middle of a side. more: m round it. u, v: moved on by that
    Plan q = p; q.x += u; q.z += v; q.e[0] -= more; q.e[1] += more; q.e[2] -= more; q.e[3] += more;
    for (int i = 0; i < 9; i++) if (i != 4) { const double a = q.e[0] + (q.e[1] - q.e[0]) * (i % 3) / 2, b = q.e[2] + (q.e[3] - q.e[2]) * (i / 3) / 2, s = std::sin(q.yaw), c = std::cos(q.yaw); if (edge.Off(q.x + a * c + b * s, q.z - a * s + b * c)) return true; }
    return false;
}
constexpr double WELL = 1, CLOSE = .3, MIDDLE = .6, MOVES = .003, JUMP = 3;      // m round it: a place to go back to, and too near. Of its middle alone. m in a tick: it drives, and it was put somewhere else
constexpr int REST = 15, TIMES = 3;                                // ticks until it is set back again; so often in a row
bool Wall::Step(Edge& edge, uintptr_t id, const std::vector<Plan>& parts, double u, double v, Plan* back) {
    if (parts.empty() || !std::isfinite(parts[0].x + parts[0].z + parts[0].yaw + u + v)) return false;
    const Plan& p = parts[0]; if (id != who) { *this = {}; who = id; }
    if (wait > 0) wait--; if (std::hypot(u, v) > JUMP) u = v = 0;
    auto Any = [&](double more, double a, double b) { return std::any_of(parts.begin(), parts.end(), [&](const Plan& q) { return Over(edge, q, more, a, b); }); };
    auto Near = [&](double x, double z) { for (int k = 0; k < 8; k++) if (edge.Off(x + MIDDLE * std::sin(k * TURN / 8), z + MIDDLE * std::cos(k * TURN / 8))) return true; return edge.Off(x, z); };
    const bool lost = Near(p.x + 2 * u, p.z + 2 * v); if (!lost) { mid = p; some = true; }
    if (lost && some && edge.Away(p.x + 30 * u, p.z + 30 * v, 20) <= edge.Away(p.x, p.z, 20)) { *back = clear ? safe : mid; wait = REST; return true; }      // it would fall: at once
    if (!Any(WELL, 0, 0)) { safe = p; clear = true; again = 0; return false; }
    if (!clear || wait || std::hypot(u, v) < MOVES || !Any(CLOSE, 3 * u, 3 * v)) return false;
    bool out = false; for (const Plan& q : parts) out |= Over(edge, q, CLOSE, 3 * u, 3 * v) && edge.Away(q.x + 30 * u, q.z + 30 * v, 40) < edge.Away(q.x, q.z, 40); if (!out) return false;      // it is on its way back, or along it
    if (again++ >= TIMES) { clear = false; return false; }         // it does not fit in there any more: only its middle counts until it is well inside again
    *back = safe; wait = REST; return true;
}
std::vector<double> Inward(Edge& edge, double x, double z, double yaw) {
    constexpr double FREE = 40; std::vector<double> v; const double half = TURN / 2; if (edge.Ahead(x, z, yaw, FREE) >= FREE) return { yaw };
    std::vector<std::pair<double, double>> rest; for (double t : { half, .75 * half, -.75 * half, .5 * half, -.5 * half, .25 * half, -.25 * half, 0. }) { const double a = std::remainder(yaw + t, TURN), free = edge.Ahead(x, z, a, FREE); if (free >= FREE) v.push_back(a); else rest.push_back({ free, a }); }
    std::stable_sort(rest.begin(), rest.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); for (const auto& r : rest) v.push_back(r.second); return v;
}
}

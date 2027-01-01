#include "../src/company/edge.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <functional>
using namespace economy;
static int asked = 0;
static Plot Map(double size, std::function<bool(double, double)> has = [](double, double) { return true; }) {
    return { 0, 0, size, size, [=](double x, double z) { asked++; return x >= 0 && z >= 0 && x < size && z < size && has(x, z); } };
}
struct Player {                                                    // is looked at twice a second, as in the game
    Edge& e; double x, z, reach = 5; bool free = true, on_foot = false; int cards = 0; bool was = false;
    void Look(double speed) { e.Step(.5, x, z, reach, on_foot ? 0 : speed, free); if (e.Up() && !was) cards++; was = e.Up(); }
    void Stand(double s) { for (double t = 0; t < s; t += .5) Look(0); }
    void Go(double tx, double tz, double speed) { while (std::hypot(tx - x, tz - z) > 1e-6) { const double d = std::hypot(tx - x, tz - z), k = std::min(1., speed * .5 / d); x += (tx - x) * k; z += (tz - z) * k; Look(speed); } }
};
int main() {
    { Edge e; e.Open(Map(1024)); bool ok = true; for (double d : { 0., 1., 3., 7., 20., 39. }) ok &= std::fabs(e.Away(d, 500, 45) - d) < .3 && std::fabs(e.Away(1024 - d, 500, 45) - d) < .3 && std::fabs(e.Away(500, d, 45) - d) < .3; Check("how far the edge is, on each side", ok);
      Check("none in the middle", e.Away(500, 500, 40) == 40); Check("beyond it there is nothing left to go", e.Away(-3, 500, 40) == 0 && e.Away(500, 1100, 40) == 0); Check("in a corner", std::fabs(e.Away(4, 2, 40) - 2) < .3); }
    { Edge e; e.Open({ -512, -256, 512, 256, [](double, double) { return true; } }); Check("a map whose middle is 0, 0", std::fabs(e.Away(-509, 0, 40) - 3) < .3 && std::fabs(e.Away(0, 250, 40) - 6) < .3 && e.Away(0, 0, 40) == 40); }
    { Edge e; e.Open(Map(600, [](double x, double z) { return x < 300 || z < 300; }));      // an L: the corner of 300 m is missing
      Check("L: the inner sides are edges", std::fabs(e.Away(295, 450, 40) - 5) < .3 && std::fabs(e.Away(450, 290, 40) - 10) < .3); Check("L: the inner corner", std::fabs(e.Away(296, 296, 40) - std::hypot(4, 4)) < .4); Check("L: none where the two legs meet", e.Away(150, 150, 40) == 40);
      Player p{ e, 150, 450 }; p.Go(297, 450, 3); p.Stand(1); Check("L: it asks there too", p.cards == 1); }
    { Edge e; auto hole = [](double x, double z) { return std::hypot(x - 300, z - 300) > 30; }; e.Open(Map(600, hole)); Check("a hole is no edge", e.Away(268, 300, 40) == 40 && e.Away(300, 300, 40) == 40);
      Player p{ e, 200, 300 }; p.Go(268, 300, 2); p.Stand(60); Check("nobody is asked beside a hole", p.cards == 0); p.Go(4, 300, 2); p.Stand(5); Check("but at the edge behind it", p.cards == 1); }
    { Edge e; e.Open(Map(600, [](double x, double z) { return std::hypot(x - 20, z - 300) > 8; })); Check("a hole close to the edge does not hide it", std::fabs(e.Away(30, 300, 40) - 30) < 3 && std::fabs(e.Away(3, 300, 40) - 3) < .3); }
    { Edge e; e.Open(Map(600, [](double x, double z) { return x < 300 || z < 290 || z > 310; })); Check("a slot that is open to the outside is an edge", std::fabs(e.Away(400, 285, 40) - 5) < .4); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.Go(3, 300, 2); p.Stand(2); Check("it asks who walks up to it", p.cards == 1 && e.Up()); p.Stand(20); Check("ignored: it goes", !e.Up()); p.Stand(3600); Check("and stays away for who stands there", p.cards == 1);
      p.Go(30, 300, 2); p.Go(3, 300, 2); p.Stand(5); Check("30 m are not well away", p.cards == 1); p.Go(45, 300, 2); p.Go(3, 300, 2); p.Stand(5); Check("45 m are: asked anew", p.cards == 2); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; for (int i = 0; i < 7200; i++) { p.x = i % 2 ? .02 : -.02; p.Look(.08); } Check("on the line, trembling, for an hour: once", p.cards == 1);
      Edge f; f.Open(Map(600)); Player q{ f, .01, 300 }; q.Stand(2); const int n = asked; q.Stand(600); Check("who stands still costs next to nothing", asked - n < 400); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.reach = 10; p.Go(8, 300, 2); for (int i = 0; i < 200; i++) { p.Go(8, 560, 3); p.Go(25, 560, 2); p.Go(4, 40, 3); p.Go(30, 300, 3); } Check("a long day along the edge: once", p.cards == 1); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.reach = 9; for (double x = 300; x > 1; x -= 10) { p.x = x; p.Look(20); } Check("driving fast at it: nothing comes up", p.cards == 0); p.x = 2; p.Look(3); Check("nor the moment one is slow", p.cards == 0); p.Stand(1); Check("once one has stopped there", p.cards == 1); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.reach = 9; p.Go(5, 300, 15); p.Go(5, 500, 15); p.Go(200, 500, 15); Check("driving past it fast: never", p.cards == 0); p.Go(5, 500, 15); p.Go(-20, 500, 15); p.Stand(2); Check("over it: asked, as there is nothing more out there", p.cards == 1); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.Go(3, 300, 2); p.Stand(2); e.Done(); Check("answered: it goes at once", !e.Up()); p.Stand(100); Check("and stays away", p.cards == 1); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.free = false; p.Go(3, 300, 2); p.Stand(60); Check("not while something else is on the screen", p.cards == 0); p.free = true; p.Stand(2); Check("but after it", p.cards == 1); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.reach = 12; p.Go(10, 300, 2); p.Stand(2); p.reach = 5; p.Stand(3); Check("getting out of the machine does not take it away", e.Up()); p.Go(20, 300, 2); Check("walking off does", !e.Up() && p.cards == 1); }
    { Edge e; e.Open(Map(60)); Player p{ e, 30, 30 }; p.Go(3, 30, 2); p.Stand(20); p.Go(30, 30, 2); p.Go(3, 30, 2); p.Stand(2); Check("on a small map the middle is well away", p.cards == 2); }
    { Edge e; e.Open(Map(600)); Player p{ e, 300, 300 }; p.Go(3, 300, 2); p.Stand(2); e.Open(Map(600)); Check("another map: it is gone", !e.Up()); Edge none; Player q{ none, 3, 3 }; q.Stand(10); Check("no map known: nothing", q.cards == 0 && none.Away(1, 1, 40) == 40); p.x = NAN; p.Stand(5); Check("nor for a place that is none", !e.Up()); }
    { asked = 0; Edge e; e.Open(Map(1024, [](double x, double z) { return std::hypot(x - 500, z - 500) > 100; })); Player p{ e, 380, 500 }; for (int i = 0; i < 1000; i++) { p.x = 500 + 105 * std::cos(i * .05); p.z = 500 + 105 * std::sin(i * .05); p.Look(3); } Check("round a large hole it stays cheap", asked < 1000 * 300 && p.cards == 0); }
    const auto At = [](double x, double z, double deg, double half, double lng) { Plan p; p.x = x; p.z = z; p.yaw = deg / 57.29578; p.e[0] = -half; p.e[1] = half; p.e[2] = -lng; p.e[3] = lng; return p; };
    { // the wall: whatever drives at the edge, at any speed and angle, does not get over it
        struct Car { Plan p; double speed = 0; }; auto Drive = [](Edge& e, Wall& w, Car& c, double s, int* stops, bool held, const std::function<bool(double, double)>& off) {
            bool over = false; double dx = 0, dz = 0; for (int i = 0; i < s * 60; i++) { Plan b; if (w.Step(e, 7, { c.p }, dx, dz, &b)) { c.p = b; (*stops)++; dx = dz = 0; if (!held) c.speed = 0; else c.speed = .2; }
                dx = std::sin(c.p.yaw) * c.speed / 60; dz = std::cos(c.p.yaw) * c.speed / 60; c.p.x += dx; c.p.z += dz; over |= off(c.p.x, c.p.z); if (held) c.speed = std::min(c.speed + .1, 28.); } return over; };
        bool over = false, none = false; int most = 0;
        for (double speed : { .3, 1.4, 5., 14., 28. }) for (double turn : { 0., 20., 45., 70., 85., 180. }) for (double back : { 1., -1. }) for (int big = 0; big < 2; big++) {
            Edge e; e.Open(Map(600)); Wall w; Car c; c.p = At(300, 560, turn + (back < 0 ? 180 : 0), big ? 1.3 : .3, big ? 4 : .3); c.speed = speed * back; int stops = 0;
            over |= Drive(e, w, c, 40 / speed * 15, &stops, false, [](double x, double z) { return x < 0 || z < 0 || x > 600 || z > 600; }); none |= !stops && turn != 180; most = std::max(most, stops); }
        Check("nobody gets over the edge", !over); Check("and it stops them, once", !none && most == 1);
        { Edge e; e.Open(Map(600)); Wall w; Car c; c.p = At(300, 560, 0, 1.3, 4); c.speed = 10; int stops = 0; const bool o = Drive(e, w, c, 60, &stops, true, [](double, double z) { return z > 600; }); Check("who keeps the pedal down stays inside too", !o && stops > 5 && c.p.z < 600); }
        { Edge e; e.Open(Map(600)); Wall w; Car c; c.p = At(300, 560, 0, 1.3, 4); c.speed = 5; int stops = 0; Drive(e, w, c, 20, &stops, false, [](double, double) { return false; }); Check("it stands inside, close to the edge", stops == 1 && c.p.z > 593 && c.p.z + 4 < 600);
          c.speed = -3; stops = 0; Drive(e, w, c, 10, &stops, false, [](double, double) { return false; }); Check("and backs away freely", !stops && c.p.z < 575); }
        { Edge e; e.Open(Map(600)); Wall w; Car c; c.p = At(300, 598, 0, 1.3, 4); c.speed = -1; int stops = 0; Drive(e, w, c, 5, &stops, false, [](double, double) { return false; }); Check("one that stands over it when the map opens drives off", !stops && c.p.z < 594); }
        { Edge e; e.Open(Map(600)); Wall w; Car c; c.p = At(300, 595, 90, 1.3, 4); c.speed = 8; int stops = 0; Drive(e, w, c, 20, &stops, false, [](double, double) { return false; }); Check("along the edge, 5 m from it: nothing stops it", !stops); }
        { Edge e; e.Open(Map(600)); Wall w; Plan truck = At(300, 560, 180, 1.3, 4), b; bool hit = false; double rear = 0; for (int i = 0; i < 1200 && !hit; i++) { truck.z += .03; Plan trailer = At(300, truck.z + 9, 180, 1.3, 5); hit = w.Step(e, 7, { truck, trailer }, 0, .03, &b); rear = trailer.z + 5; } Check("a trailer that is backed over it counts", hit && rear < 600 && rear > 599); }
        { Edge e; e.Open(Map(600, [](double x, double z) { return std::hypot(x - 300, z - 300) > 30; })); Wall w; Car c; c.p = At(300, 250, 0, 1.3, 4); c.speed = 5; int stops = 0; Drive(e, w, c, 10, &stops, false, [](double, double) { return false; }); Check("a hole is no edge to it", !stops); }
        { Edge e; e.Open(Map(600)); auto To = [&](double x, double z, double yaw) { return Inward(e, x, z, yaw / 57.29578)[0] * 57.29578; }; auto Same = [](double a, double b) { return std::fabs(std::remainder(a - b, 360)) < .01; };
          Check("it turns them round", Same(To(300, 596, 0), 180) && Same(To(300, 596, 30), 210) && Same(To(596, 300, 90), 270)); Check("who faces inwards stays as they are", Same(To(300, 596, 170), 170)); Check("in a corner it finds the way out", std::fabs(std::remainder(To(596, 596, 0) - 180, 360)) < 91); }
    }
    Check("the gap between two", std::fabs(Gap(At(0, 0, 0, 1, 3), At(0, 10, 0, 1, 3)) - 4) < 1e-6 && Gap(At(0, 0, 0, 1, 3), At(0, 5, 0, 1, 3)) == 0 && Gap(At(0, 0, 0, 1, 6), At(0, 0, 90, 1, 6)) == 0 && std::fabs(Gap(At(0, 0, 0, 1, 1), At(4, 0, 45, 1, 1)) - (3 - std::sqrt(2.))) < 1e-6);
    Check("a trailer behind a truck, straight and in a turn", Hitched(At(0, 0, 0, 1.2, 3), At(0, -7.2, 0, 1.2, 4)) && Hitched(At(0, 0, 90, 1.2, 3), At(-6.5, -2.8, 45, 1.2, 4)) && Hitched(At(100, 50, 30, 1.2, 3), At(100 - 7.2 * .5, 50 - 7.2 * .8660254, 30, 1.2, 4)));
    Check("beside it, or a way off: not hitched", !Hitched(At(0, 0, 0, 1.2, 3), At(2.6, 0, 0, 1.2, 4)) && !Hitched(At(0, 0, 0, 1.2, 3), At(0, -9, 0, 1.2, 4)));
    Check("what stands on it", Covers(At(10, 10, 30, 1.5, 6), 10 + 4 * .5, 10 + 4 * .866) && !Covers(At(10, 10, 30, 1.5, 6), 14, 10)); return Done();
}

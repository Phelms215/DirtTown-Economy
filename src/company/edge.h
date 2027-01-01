// The edge of a map: how far it is, and when to ask the player whether they want to go on to another one. It knows nothing of the game.
// The ground may have any shape. A hole in it is no edge: one cannot leave through it. Heights are never asked for, so water and cliffs are no edge either.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace economy {
struct Plot { double x0 = 0, z0 = 0, x1 = 0, z1 = 0; std::function<bool(double x, double z)> has; };      // all its ground lies within these; has: there is some at that place
class Edge {
public:
    static constexpr double SLOW = 5, SHOWS = 15, BACK = 40;       // m/s; s until it counts as ignored; m from the edge before it asks anew
    void Open(Plot f);                                           // another map
    double Away(double x, double z, double within);                // m to the edge, or `within` when it is not nearer than that
    // Now and then. reach: what counts as near. free: nothing else has the player's eyes
    void Step(double seconds, double x, double z, double reach, double speed, bool free);
    bool Up() const { return stage == UP; }                        // ask now
    void Stay() { shown = 0; }                                     // somebody stands there and thinks it over
    void Done() { if (stage == UP) stage = QUIET; }                // answered
    bool Off(double x, double z) { return field.has && Outside(x, z); }      // one falls there
    double Ahead(double x, double z, double way, double most);     // m from there that way to the edge, or `most`
private:
    enum Stage { READY, UP, QUIET } stage = READY;
    bool Outside(double x, double z);                              // no ground there, and none between it and the far outside
    Plot field; std::map<std::pair<int, int>, bool> out;         // out: by squares of 4 m, asked once
    double back = BACK, calm = 0, shown = 0, held = 0, away = 0, was[2] = {}, asked = -1;
};
// A machine from above: its place, its turn and what it covers in its own frame, across from, to, along from, to
struct Plan { double x = 0, z = 0, yaw = 0; double e[4] = { -1, 1, -1, 1 }; };
bool Covers(const Plan& p, double x, double z);
double Gap(const Plan& a, const Plan& b);                          // m between them, 0 when they touch
bool Hitched(const Plan& puller, const Plan& trailer);             // as far as one can tell from above: end to end, and touching
// Nobody gets over the edge: whoever is about to is set back to where they last stood well inside
class Wall {
public:
    void Open() { *this = {}; }                                    // another map
    // Each tick. id: of what the player is or sits in. parts: that, and then what it pulls. u, v: how far it came since the last tick, in m. True: it is to be put at `back`, at rest
    bool Step(Edge& edge, uintptr_t id, const std::vector<Plan>& parts, double u, double v, Plan* back);
private:
    uintptr_t who = 0; bool clear = false, some = false; Plan safe, mid; int wait = 0, again = 0;      // clear: safe is a place where all of it was inside. some: mid is one where its middle was
};
// Which ways to face, the best one first, for who stands before the edge turned `yaw`. Away from it already: that way
std::vector<double> Inward(Edge& edge, double x, double z, double yaw);
}

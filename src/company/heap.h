// Loose material tipped on the ground: a heap that grows, with sides as steep as earth lies. The ground is cells with four layers each, from the
// bottom up. All that is paid for ends up on the ground, or is said to be left over.
#pragma once
#include <functional>
#include <vector>

namespace economy {
struct Sheet { int material = 0, extra = 0; float thick = 0; };    // extra: bits of the game's own. They stay with the cell
struct Land {
    float cell = .25f; virtual ~Land() = default;
    virtual bool Get(double x, double z, Sheet out[4], float* base) = 0;      // false off the map
    virtual bool Set(double x, double z, const Sheet in[4]) = 0;
};
constexpr double STEEP = .55;                                      // rise by run
double HeapRadius(double m3); double HeapHeight(double m3);        // on flat ground
double HeapReach(double m3);                                        // as far as it may run out, on a slope or beside a machine
double Lying(Land& land, double x, double z, int material, double r);      // m3 of it within r
double PourSeconds(double m3);                                     // quick, but one sees it come. More takes longer
// m3 more onto the heap at x, z which has `there` already. shut: where nothing may come down, as under a machine. How much was laid
double Tip(Land& land, double x, double z, int material, double there, double m3, const std::function<bool(double x, double z)>& shut);
}

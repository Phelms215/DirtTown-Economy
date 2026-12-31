// Loose material by the m3: ordered on a site, then a flag shows where it is to go, and it is tipped there. It comes by itself, unless another mod brings it by truck.
#pragma once
#include "../third_party/modloader/modloader.h"
#include "company/web.h"
#include <string>
namespace loose {
constexpr double LEAST = 1, MOST = 200;                            // m3 in one order
void Init(const MLApi* api, const char* mod, const char* folder);
void Site();
double Price(uintptr_t site, const economy::Loose& l);             // dollars for one m3, now and here. Never less than the game buys it for
void Start(const economy::Loose& l, double m3);                    // the flag is in one's hand
void Stop();
bool Placing();
void Tick(uintptr_t site, const double me[3]);                     // while placing
void Run(uintptr_t site, const double me[3]);                      // what is on its way
double Tipped(uint32_t order, double m3);                          // by the mod that brings it: so much is there. What is still to come
void GiveBack(uint32_t order);
void Draw(uintptr_t site);
void Frame(uintptr_t site);
}

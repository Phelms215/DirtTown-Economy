// What other mods hear of the company's contracts, see sdk/economy.h. What counts as a change is in company/standing.h
#pragma once
#include "../sdk/economy.h"
#include "../third_party/modloader/modloader.h"
namespace contracts {
void Init(const MLApi* api, const char* mod);
void Site();                                                      // another map
void Tick(uintptr_t site);
int Of(const char* id, EconomyContract* out);
int On(const char* mod, void (*heard)(uintptr_t site, const EconomyContract* now, int before));
}

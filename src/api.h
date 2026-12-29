// What other mods get (sdk/economy.h), and the calls out to them
#pragma once
#include "../sdk/economy.h"
#include "company/company.h"
#include "../third_party/modloader/modloader.h"
#include <functional>
namespace api {
void Init(const MLApi* ml, const char* mod);
bool Lay(uintptr_t site, const economy::Contract& c, const economy::Data& file, std::string* why);      // the pieces a contract brings
void Take(uintptr_t site, const EconomyTruck& t, economy::Data* out);           // what the other mods have on it
void Put(uintptr_t site, const EconomyTruck& t, const economy::Data& from);
}

// What other mods get (sdk/economy.h), and the calls out to them
#pragma once
#include "../sdk/economy.h"
#include "company/company.h"
#include "../third_party/modloader/modloader.h"
#include <functional>
namespace api {
void Init(const MLApi* ml, const char* mod);
bool Lay(uintptr_t site, const economy::Contract& c, const economy::Data& file, std::string* why);      // the pieces a contract brings
void Laid();                                                       // another map: nothing is put up there yet
void Take(uintptr_t site, const EconomyTruck& t, economy::Data* out);           // what the other mods have on it
uint32_t Offer(uintptr_t site, const std::string& item, const std::string& title, int sort, double left, double kg, double x, double z);      // to whoever brings orders by truck. 0: it comes as always
bool Carried();                                                    // there is someone who brings orders by truck
void Put(uintptr_t site, const EconomyTruck& t, const economy::Data& from);
}

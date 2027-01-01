// What a truck has on it when it stands at the edge of the map: what that is, what it brings, and the sale. The card is border.cpp's, the sums are in company/supply.h
#pragma once
#include "../sdk/economy.h"
#include "../third_party/modloader/modloader.h"
#include "company/supply.h"
#include <string>
#include <vector>
namespace sell {
void Init(const MLApi* api, const char* mod);
void Site();                                                      // another map
void Tick(uintptr_t site);                                        // looks over what lies on this map, and finds clients for it
std::vector<economy::Lot> Look(uintptr_t site, uintptr_t machine, bool deliver);      // what its load would bring, with what is hitched to it. Empty: nothing worth a word
bool Do(uintptr_t site, uintptr_t machine, bool deliver, std::string* said);      // takes it off and pays. said: what to tell the player, either way
void Page(uintptr_t site);                                        // on the page one gets to from the card
void Prices();                                                    // the page of a yard that buys
// for other mods, see sdk/economy.h
int Good(const EconomyGood* good); double Demand(const char* good); int SetDemand(const char* good, double demand); double Price(const char* good); int Want(const EconomyWant* want); int OnDelivery(const char* mod, void (*heard)(uintptr_t site, const EconomyDelivery* d));
}

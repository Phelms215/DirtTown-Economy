// Land for sale: every map that is installed has a page, and the company's own ones can be sold there. Who owns what, and every sum, is in company/land.h
#pragma once
#include "../third_party/modloader/modloader.h"
#include "pages.h"
#include <string>
#include <utility>
#include <vector>
namespace estate {
void Site(uintptr_t site);                                        // another map
void Tick(uintptr_t site);                                        // keeps what stands on the open map, when it is the company's, and tells of new offers
std::vector<std::pair<std::string, std::string>> Parts();
void Page(const pages::Where& w, const std::string& path);        // "": what is for sale. yours. map/<its name here>
int Worth(uintptr_t site, const char* mod, double dollars, const char* includes);      // for other mods, see sdk/economy.h
}

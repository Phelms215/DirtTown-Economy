// What stands on the sites that are not the company's own: shops, used machines, hire, banks, bids, and the page one starts on.
#pragma once
#include "company/web.h"
#include "pages.h"
namespace sites {
bool Open(const economy::Site& s);                                 // false: a shop with nothing to sell, as when the mod it is for is not there
std::vector<std::pair<std::string, std::string>> Parts(const economy::Site& s);      // the tabs under its banner: path, name
void Draw(const pages::Where& w, const economy::Site& s, const std::string& path);
int Carted();                                                      // how many things are in the shopping cart
void Cart(const pages::Where& w);                                  // its page
void Clear();                                                      // the shops' search box
void Start(const pages::Where& w, const std::string& search);     // the first page: where to go, what to do next, and what a search finds
}

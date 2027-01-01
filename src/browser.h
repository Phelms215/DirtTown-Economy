// The company's browser: a window with an address, back and forward, bookmarks, and the site that is open under it.
#pragma once
#include "pages.h"
#include "company/web.h"
#include "../sdk/economy.h"
namespace browser {
void Init(const MLApi* api, const char* mod);
void Go(const std::string& address);                               // "bidboard.dirt/offers", "office/fleet", or words to search for
const std::string& Here();                                          // the address that is open
void Fresh();                                                      // another company: from the start
bool Frame(const pages::Where& w, const char* close);              // fills the window that is open. True: closed. close: what its cross does
std::vector<const economy::Site*> All();                             // of the data files and of code mods, without shops that have nothing to sell
int Site(const EconomySite* s);                                      // one that a code mod draws
}

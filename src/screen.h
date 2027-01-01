// The company's window in the game, and our board in place of the forward station's.
#pragma once
#include "../third_party/modloader/modloader.h"
#include <string>
namespace screen {
void Init(const MLApi* api, const char* mod);
void Site();
void Tick();                                                      // the key
void Frame(uintptr_t site);
void AtEdge();                                                    // the player was stopped at the edge of the map: the page with the other maps
void Close();
bool IsOpen();
void Open(const std::string& address);                            // only with a map open
}

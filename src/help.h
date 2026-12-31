// The keys, on a card at the right edge of the screen, and the help page in the office
#pragma once
#include <string>
namespace help {
void Tick();                                                      // its key
void Frame();                                                     // the card, while a company is being played
void Goals();                                                     // what the contract on this map asks for, at the top right
void Page();
std::string Key(const char* setting);                             // what it is set to: "F2"
}

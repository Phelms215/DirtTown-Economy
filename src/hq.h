// The headquarters on the ground: areas are marked by walking to two corners, and drawn as lines on the home map.
#pragma once
#include "../third_party/modloader/modloader.h"
#include <string>
namespace hq {
void Init(const MLApi* api, const char* mod, const char* folder);
void Site();
void Start(const std::string& kind);                               // marking begins; "" ends it
const std::string& Marking();
void Tick(uintptr_t site, const double me[3]);
void Draw(uintptr_t site);
void Frame();                                                      // what to do next, while marking
}

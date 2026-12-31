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
void Line(uintptr_t site, int model, double x0, double z0, double x1, double z1);      // a strip that follows the ground
void Frame();                                                      // what to do next, while marking
}

// A load of loose material as it lies in a bed or a bucket, written as text so that it can ride in the company's file to another map.
// Materials go by name: every map numbers its own.
#pragma once
#include "data.h"
#include <cstdint>
#include <functional>

namespace economy {
struct BedCell { uint8_t mat[4] = {}; float thick[4] = {}; };      // four layers from below; the byte's upper three bits are a state of the game's own
struct Bed { int nx = 0, nz = 0; double cell = 0; std::vector<BedCell> cells; std::vector<double> dust; };      // cell: m2 of one. dust: m3 of each material that lies in no cell yet
double Volume(const Bed& b);
void Write(const Bed& b, const std::function<std::string(int)>& name, Table* out);
// number: of a material here, or -1; `lost` gets each name this map does not know, which then comes back as `instead`
bool Read(const Table& t, const std::function<int(const std::string&)>& number, int instead, Bed* out, std::vector<std::string>* lost, std::string* why);
}

// The company's file may hold more than this version knows, written by a newer one or by hand. That is carried along and written back.
#pragma once
#include "data.h"

namespace economy {
Data Strangers(const Data& read);                                  // only what we do not know, and by what each of it belongs to something
void Merge(Data* out, const Data& strange);                        // back into what is about to be written. What belonged to something that is gone goes with it
}

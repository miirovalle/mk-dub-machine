#pragma once

// Factory presets. Each preset is a sparse list of parameter overrides applied
// on top of the parameter defaults, which keeps the definition readable and
// means a preset never has to track every parameter in the plug-in.

#include "Params.h"

namespace mkdub
{

struct PresetEntry
{
    Param param;
    float value;
};

struct FactoryPreset
{
    const char* name;
    const char* category;
    const char* description;
    const PresetEntry* entries;
    int count;
};

int getNumFactoryPresets();
const FactoryPreset& getFactoryPreset (int index);
int findFactoryPreset (const char* name);

// Fills `dest` (kNumParams entries, real units) with the defaults, then applies
// the preset overrides.
void applyFactoryPreset (int index, float* dest);

} // namespace mkdub

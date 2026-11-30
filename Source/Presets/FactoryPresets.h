#pragma once

#include <vector>

namespace vox
{

/** One parameter of a preset: the id from Params.cpp and its value in real units
    (per cent, seconds, semitones ... exactly as the control shows it). */
struct PresetValue
{
    const char* id;
    float value;
};

/** A factory preset. Everything that is not listed stays at its default.

    morphB / morphC / morphD describe the other three corners of the MORPH pad as changes
    against the preset itself, which is corner A. Left empty, a corner equals the preset. */
struct FactoryPreset
{
    const char* name;
    const char* category;
    const char* description;
    std::vector<PresetValue> values;
    const char* evolveShape = "";
    std::vector<PresetValue> morphB, morphC, morphD;
};

const std::vector<FactoryPreset>& factoryPresets();

/** The categories, in the order the browser lists them. */
const std::vector<const char*>& presetCategories();

/** Fills an EVOLVE curve with a named shape: "rise", "fall", "arc", "valley", "wave",
    "steps", "swell", "late". Anything else gives the default eased rise. */
void fillEvolveShape (const char* shape, float* points, int numPoints);

} // namespace vox

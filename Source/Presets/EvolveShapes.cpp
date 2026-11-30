#include "FactoryPresets.h"

#include <cmath>
#include <cstring>

namespace vox
{

const std::vector<const char*>& presetCategories()
{
    static const std::vector<const char*> categories { "Ethereal Vocals", "Cinematic", "Ambient", "Electronic", "Experimental", "Subtle Mixing" };
    return categories;
}

void fillEvolveShape (const char* shape, float* points, int numPoints)
{
    const auto is = [shape] (const char* name) { return shape != nullptr && std::strcmp (shape, name) == 0; };
    const float pi = 3.14159265f;

    for (int i = 0; i < numPoints; ++i)
    {
        const float t = numPoints > 1 ? (float) i / (float) (numPoints - 1) : 0.0f;
        const float eased = t * t * (3.0f - 2.0f * t);
        float v = eased;

        if (is ("fall"))            v = 1.0f - eased;
        else if (is ("arc"))        v = std::sin (pi * t);
        else if (is ("valley"))     v = 1.0f - std::sin (pi * t);
        else if (is ("wave"))       v = 0.5f - 0.5f * std::cos (4.0f * pi * t);
        else if (is ("steps"))      v = std::floor (t * 4.0f) / 3.0f;
        else if (is ("swell"))      v = t * t * t;
        else if (is ("late"))       v = t < 0.6f ? 0.0f : (t - 0.6f) / 0.4f;

        points[i] = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    }
}

} // namespace vox

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

/** Building blocks shared by every VOXSHIMMER engine: maths, random numbers, smoothing,
    delay memory, filters and the time-domain pitch shifter. Header only, no JUCE. */
namespace vox::dsp
{

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) noexcept  { return x < lo ? lo : (x > hi ? hi : x); }
inline float clamp01 (float x) noexcept                     { return clampf (x, 0.0f, 1.0f); }
inline float lerp (float a, float b, float t) noexcept      { return a + (b - a) * t; }
inline float dbToGain (float db) noexcept                   { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept                    { return 20.0f * std::log10 (std::max (g, 1.0e-10f)); }
inline float semitonesToRatio (float st) noexcept           { return std::exp2 (st * (1.0f / 12.0f)); }
inline float fracf (float x) noexcept                       { return x - std::floor (x); }

inline int nextPow2 (int n) noexcept
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

/** tanh-like saturator: slope 1 at the origin, never beyond +-1. */
inline float softSat (float x) noexcept
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Untouched below the knee, then bends smoothly into the ceiling of +-1. */
inline float softLimit (float x, float knee = 0.75f) noexcept
{
    const float a = std::abs (x);

    if (a <= knee)
        return x;

    const float span = 1.0f - knee;
    const float over = (a - knee) / span;
    const float y = knee + span * (over / (1.0f + over));
    return x < 0.0f ? -y : y;
}

inline bool isBad (float x) noexcept    { return ! (std::abs (x) < 1.0e6f); }     // NaN, Inf or absurd

/** Equal-power pan gains for a position of -1 (left) .. +1 (right). */
inline void panGains (float pan, float& left, float& right) noexcept
{
    const float a = (clampf (pan, -1.0f, 1.0f) + 1.0f) * (kPi * 0.25f);
    left = std::cos (a);
    right = std::sin (a);
}

// ---------------------------------------------------------------------------------------
struct Rng
{
    uint32_t state = 0x9E3779B9u;

    Rng() = default;
    explicit Rng (uint32_t seed) noexcept : state (seed ? seed : 0x9E3779B9u) {}

    uint32_t nextInt() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    float uni() noexcept    { return (float) (nextInt() >> 8) * (1.0f / 16777216.0f); }      // 0 .. 1
    float bi() noexcept     { return uni() * 2.0f - 1.0f; }                                  // -1 .. 1
};

/** One-pole glide towards a target. */
struct Glide
{
    float value = 0.0f, coeff = 1.0f;

    void setTime (float seconds, float rate) noexcept
    {
        coeff = seconds <= 0.0f ? 1.0f : 1.0f - std::exp (-1.0f / (seconds * rate));
    }

    void snap (float v) noexcept               { value = v; }
    float next (float target) noexcept         { value += coeff * (target - value); return value; }
};

/** Linear ramp that lands on its target after a known number of steps. */
struct Ramp
{
    float value = 0.0f, step = 0.0f;

    void snap (float v) noexcept                    { value = v; step = 0.0f; }
    void aim (float target, int steps) noexcept     { step = steps > 0 ? (target - value) / (float) steps : 0.0f; if (steps <= 0) value = target; }
    float next() noexcept                           { value += step; return value; }
};

// ---------------------------------------------------------------------------------------
/** Hann window as a table: 1024 steps and a guard point. */
inline const std::array<float, 1026>& hannTable() noexcept
{
    static const std::array<float, 1026> table = []
    {
        std::array<float, 1026> t {};
        for (size_t i = 0; i < t.size(); ++i)
            t[i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / 1024.0f);
        return t;
    }();

    return table;
}

/** Hann window for a phase of 0 .. 1. */
inline float hann (float phase) noexcept
{
    const auto& t = hannTable();
    const float p = clamp01 (phase) * 1024.0f;
    const int i = (int) p;
    return t[(size_t) i] + (p - (float) i) * (t[(size_t) i + 1] - t[(size_t) i]);
}

// ---------------------------------------------------------------------------------------
/** Circular delay memory. Write first, then read: read (1) is the sample just written. */
class DelayBuffer
{
public:
    void prepare (int maxDelaySamples)
    {
        const int size = nextPow2 (std::max (16, maxDelaySamples + 8));
        data.assign ((size_t) size, 0.0f);
        mask = size - 1;
        pos = 0;
    }

    void clear() noexcept                   { std::fill (data.begin(), data.end(), 0.0f); }
    int capacity() const noexcept           { return mask - 4; }

    void write (float x) noexcept
    {
        data[(size_t) pos] = x;
        pos = (pos + 1) & mask;
    }

    float readInt (int delay) const noexcept
    {
        return data[(size_t) ((pos - delay) & mask)];
    }

    float readLinear (float delay) const noexcept
    {
        const int i = (int) delay;
        const float f = delay - (float) i;
        const float a = data[(size_t) ((pos - i) & mask)];
        const float b = data[(size_t) ((pos - i - 1) & mask)];
        return a + f * (b - a);
    }

    /** Third-order Hermite interpolation. delay >= 2. */
    float readHermite (float delay) const noexcept
    {
        const int i = (int) delay;
        const float f = delay - (float) i;
        const float ym1 = data[(size_t) ((pos - i + 1) & mask)];
        const float y0  = data[(size_t) ((pos - i) & mask)];
        const float y1  = data[(size_t) ((pos - i - 1) & mask)];
        const float y2  = data[(size_t) ((pos - i - 2) & mask)];

        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    /** Position of the next write: an absolute address for readers that keep their own. */
    int writeIndex() const noexcept         { return pos; }
    int sizeMask() const noexcept           { return mask; }
    float at (int index) const noexcept     { return data[(size_t) (index & mask)]; }

    /** Hermite read at an absolute (fractional) address. */
    float atHermite (double address) const noexcept
    {
        const double fl = std::floor (address);
        const int i = (int) fl;
        const float f = (float) (address - fl);
        const float ym1 = data[(size_t) ((i - 1) & mask)];
        const float y0  = data[(size_t) (i & mask)];
        const float y1  = data[(size_t) ((i + 1) & mask)];
        const float y2  = data[(size_t) ((i + 2) & mask)];

        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

private:
    std::vector<float> data;
    int mask = 0, pos = 0;
};

// ---------------------------------------------------------------------------------------
struct OnePole
{
    float z = 0.0f, a = 1.0f;

    void setCutoff (float hz, float sampleRate) noexcept
    {
        a = 1.0f - std::exp (-kTwoPi * clampf (hz, 1.0f, sampleRate * 0.49f) / sampleRate);
    }

    void reset() noexcept               { z = 0.0f; }
    float lp (float x) noexcept         { z += a * (x - z); return z; }
    float hp (float x) noexcept         { return x - lp (x); }
};

/** Removes DC without touching the audible band. */
struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9995f;

    void prepare (float sampleRate) noexcept    { r = 1.0f - (kTwoPi * 8.0f / sampleRate); }
    void reset() noexcept                       { x1 = y1 = 0.0f; }

    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};

/** Brings a section of a signal path in and out without a step: at 0 the section is not in
    the path at all (and need not run), at 1 the signal goes through it completely. */
struct StageBlend
{
    float value = 0.0f, target = 0.0f, step = 0.002f;
    bool asleep = true;         // it has been out of the path: its memory is stale and must be cleared when it comes back

    void setTime (float seconds, float sampleRate) noexcept    { step = 1.0f / std::max (1.0f, seconds * sampleRate); }
    void snap (bool on) noexcept                                { value = target = on ? 1.0f : 0.0f; asleep = ! on; }
    void aim (bool on) noexcept                                 { target = on ? 1.0f : 0.0f; }
    bool resting() const noexcept                               { return value <= 0.0f && target <= 0.0f; }

    /** How much of the section each of the next n samples gets. Returns true, and leaves
        'out' alone, when the section is fully in throughout. */
    bool fill (float* out, int n) noexcept
    {
        if (value >= 1.0f && target >= 1.0f)
            return true;

        for (int i = 0; i < n; ++i)
        {
            if (value < target)         value = std::min (target, value + step);
            else if (value > target)    value = std::max (target, value - step);

            out[i] = value;
        }

        return false;
    }
};

/** State-variable filter (zero-delay feedback), 12 dB per octave. Its coefficients can be
    moved in a straight line over a number of samples, so a change of cutoff never steps. */
struct Svf
{
    float g = 0.1f, k = 1.4142f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
    float dk = 0.0f, da1 = 0.0f, da2 = 0.0f, da3 = 0.0f;
    int moving = 0;

    void set (float hz, float q, float sampleRate) noexcept
    {
        g = std::tan (kPi * clampf (hz, 5.0f, sampleRate * 0.49f) / sampleRate);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        moving = 0;
    }

    /** Like set(), but reached over the next 'samples' calls of process(). */
    void glideTo (float hz, float q, float sampleRate, int samples) noexcept
    {
        if (samples <= 0)
        {
            set (hz, q, sampleRate);
            return;
        }

        const float g2 = std::tan (kPi * clampf (hz, 5.0f, sampleRate * 0.49f) / sampleRate);
        const float k2 = 1.0f / std::max (0.3f, q);
        const float t1 = 1.0f / (1.0f + g2 * (g2 + k2)), t2 = g2 * t1, t3 = g2 * t2;
        const float inv = 1.0f / (float) samples;

        dk = (k2 - k) * inv;
        da1 = (t1 - a1) * inv;
        da2 = (t2 - a2) * inv;
        da3 = (t3 - a3) * inv;
        g = g2;
        moving = samples;
    }

    void reset() noexcept   { ic1 = ic2 = 0.0f; }

    void process (float x, float& low, float& band, float& high) noexcept
    {
        if (moving > 0)
        {
            k += dk;
            a1 += da1;
            a2 += da2;
            a3 += da3;
            --moving;
        }

        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        low = v2;
        band = v1;
        high = x - k * v1 - v2;
    }

    float lowpass (float x) noexcept    { float l, b, h; process (x, l, b, h); return l; }
    float highpass (float x) noexcept   { float l, b, h; process (x, l, b, h); return h; }
};

/** Second-order section (RBJ cookbook), transposed direct form II. Like the filter above it
    can be moved to new coefficients in a straight line over a number of samples. */
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    float d[5] {};
    int moving = 0;

    void reset() noexcept   { z1 = z2 = 0.0f; }

    /** Moves to the coefficients of 'to' over the next 'samples' calls of process(). */
    void glideTo (const Biquad& to, int samples) noexcept
    {
        if (samples <= 0)
        {
            b0 = to.b0; b1 = to.b1; b2 = to.b2; a1 = to.a1; a2 = to.a2;
            moving = 0;
            return;
        }

        const float inv = 1.0f / (float) samples;
        d[0] = (to.b0 - b0) * inv;
        d[1] = (to.b1 - b1) * inv;
        d[2] = (to.b2 - b2) * inv;
        d[3] = (to.a1 - a1) * inv;
        d[4] = (to.a2 - a2) * inv;
        moving = samples;
    }

    float process (float x) noexcept
    {
        if (moving > 0)
        {
            b0 += d[0];
            b1 += d[1];
            b2 += d[2];
            a1 += d[3];
            a2 += d[4];
            --moving;
        }

        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setPeak (float hz, float q, float gainDb, float sampleRate) noexcept
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (hz, 10.0f, sampleRate * 0.49f) / sampleRate;
        const float alpha = std::sin (w) / (2.0f * std::max (0.1f, q));
        const float c = std::cos (w);
        const float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0;
        b1 = (-2.0f * c) / a0;
        b2 = (1.0f - alpha * A) / a0;
        a1 = (-2.0f * c) / a0;
        a2 = (1.0f - alpha / A) / a0;
        moving = 0;
    }

    void setLowShelf (float hz, float q, float gainDb, float sampleRate) noexcept
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (hz, 10.0f, sampleRate * 0.49f) / sampleRate;
        const float c = std::cos (w), s = std::sin (w);
        const float alpha = s / (2.0f * std::max (0.1f, q));
        const float sq = 2.0f * std::sqrt (A) * alpha;
        const float a0 = (A + 1.0f) + (A - 1.0f) * c + sq;
        b0 = A * ((A + 1.0f) - (A - 1.0f) * c + sq) / a0;
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c) / a0;
        b2 = A * ((A + 1.0f) - (A - 1.0f) * c - sq) / a0;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * c) / a0;
        a2 = ((A + 1.0f) + (A - 1.0f) * c - sq) / a0;
        moving = 0;
    }

    void setHighShelf (float hz, float q, float gainDb, float sampleRate) noexcept
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (hz, 10.0f, sampleRate * 0.49f) / sampleRate;
        const float c = std::cos (w), s = std::sin (w);
        const float alpha = s / (2.0f * std::max (0.1f, q));
        const float sq = 2.0f * std::sqrt (A) * alpha;
        const float a0 = (A + 1.0f) - (A - 1.0f) * c + sq;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * c + sq) / a0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c) / a0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * c - sq) / a0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * c - sq) / a0;
        moving = 0;
    }

    /** Magnitude of the response at a frequency, for the EQ display. */
    float magnitudeAt (float hz, float sampleRate) const noexcept
    {
        const float w = kTwoPi * hz / sampleRate;
        const float c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2.0f * w), s2 = std::sin (2.0f * w);
        const float nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const float dr = 1.0f + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return std::sqrt ((nr * nr + ni * ni) / std::max (1.0e-12f, dr * dr + di * di));
    }
};

/** Peak envelope follower with separate attack and release. */
struct EnvelopeFollower
{
    float env = 0.0f, attack = 1.0f, release = 0.001f;

    void setTimes (float attackMs, float releaseMs, float rate) noexcept
    {
        attack  = 1.0f - std::exp (-1.0f / (std::max (0.01f, attackMs) * 0.001f * rate));
        release = 1.0f - std::exp (-1.0f / (std::max (0.01f, releaseMs) * 0.001f * rate));
    }

    float process (float level) noexcept
    {
        env += (level > env ? attack : release) * (level - env);
        return env;
    }
};

// ---------------------------------------------------------------------------------------
/** Time-domain pitch shifter: four overlapping Hann grains read a delay line at the
    transposed speed. This is the classic shimmer voice - on its own it has a faint grain
    flutter, inside a diffuse tail it turns into the familiar rising halo.

    The grain rate drifts a little at random so the flutter never settles on a pitch. */
class GrainShifter
{
public:
    void prepare (double sampleRate, float maxGrainMs = 260.0f, float maxRatio = 4.0f, uint32_t seed = 1)
    {
        fs = (float) sampleRate;
        maxDelay = (int) (maxGrainMs * 0.001f * fs * 1.5f * std::max (1.0f, maxRatio - 1.0f)) + 64;
        buffer.prepare (maxDelay + 8);
        rng = Rng (seed * 2654435761u + 77u);
        setGrainMs (90.0f);
        reset();
    }

    void reset() noexcept
    {
        buffer.clear();
        master = rng.uni();

        for (int i = 0; i < kGrains; ++i)
        {
            delays[i] = 8.0f;
            lastPhase[i] = fracf (master + 0.25f * (float) i);
        }

        inc = 1.0f / grainSamples;
    }

    void setGrainMs (float ms) noexcept
    {
        grainSamples = std::max (64.0f, clampf (ms, 20.0f, 260.0f) * 0.001f * fs);
    }

    /** Keeps the memory current while the voice is silent, at almost no cost. */
    void feed (float in) noexcept   { buffer.write (in); }

    float process (float in, float ratio) noexcept
    {
        buffer.write (in);

        master += inc;

        if (master >= 1.0f)
        {
            master -= 1.0f;
            inc = 1.0f / (grainSamples * (1.0f + 0.12f * rng.bi()));
        }

        const float slope = ratio - 1.0f;
        float out = 0.0f;

        for (int i = 0; i < kGrains; ++i)
        {
            float ph = master + 0.25f * (float) i;
            if (ph >= 1.0f) ph -= 1.0f;

            if (ph < lastPhase[i])
            {
                // a new grain: start far enough back that reading faster never overtakes the write head
                const float len = 1.0f / inc;
                delays[i] = slope > 0.0f ? slope * len * 1.3f + 8.0f : 8.0f;
            }

            lastPhase[i] = ph;

            const float d = clampf (delays[i], 3.0f, (float) maxDelay);
            out += hann (ph) * buffer.readHermite (d);
            delays[i] -= slope;
        }

        return out * 0.5f;
    }

private:
    static constexpr int kGrains = 4;

    DelayBuffer buffer;
    Rng rng;
    float fs = 48000.0f, grainSamples = 4320.0f, master = 0.0f, inc = 1.0f / 4320.0f;
    float delays[kGrains] {}, lastPhase[kGrains] {};
    int maxDelay = 0;
};

} // namespace vox::dsp

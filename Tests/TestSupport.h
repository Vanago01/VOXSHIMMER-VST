#pragma once

#include "PluginProcessor.h"
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

/** Helpers for the headless tests: a host around the processor, a synthetic singer,
    measurements, and a WAV writer for listening to what was rendered. */
namespace test
{

struct Stereo
{
    std::vector<float> left, right;

    explicit Stereo (size_t samples = 0) : left (samples, 0.0f), right (samples, 0.0f) {}
    size_t size() const     { return left.size(); }
};

inline float rmsOf (const std::vector<float>& x, size_t from, size_t to)
{
    to = std::min (to, x.size());
    if (to <= from) return 0.0f;

    double sum = 0.0;
    for (size_t i = from; i < to; ++i)
        sum += (double) x[i] * (double) x[i];

    return (float) std::sqrt (sum / (double) (to - from));
}

inline float peakOf (const Stereo& s, size_t from = 0, size_t to = (size_t) -1)
{
    to = std::min (to, s.size());
    float peak = 0.0f;

    for (size_t i = from; i < to; ++i)
        peak = std::max (peak, std::max (std::abs (s.left[i]), std::abs (s.right[i])));

    return peak;
}

inline bool allFinite (const Stereo& s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if (! std::isfinite (s.left[i]) || ! std::isfinite (s.right[i]))
            return false;

    return true;
}

inline float toDb (float gain)      { return 20.0f * std::log10 (std::max (gain, 1.0e-10f)); }

// ---------------------------------------------------------------------------------------
/** Something like a sung phrase: a pulse train with vibrato through three formants,
    in phrases with breaths between them, and a little consonant noise at the onsets. */
inline Stereo singer (double sampleRate, double seconds, float baseHz = 220.0f, uint32_t seed = 7)
{
    const auto n = (size_t) (sampleRate * seconds);
    Stereo out (n);
    juce::Random random ((juce::int64) seed);

    struct Formant { float hz, bw, gain; };
    const Formant formants[3] { { 700.0f, 110.0f, 1.0f }, { 1220.0f, 120.0f, 0.5f }, { 2600.0f, 160.0f, 0.25f } };
    double y1[3] {}, y2[3] {};
    double phase = 0.0, vibrato = 0.0;
    const float notes[] { 0.0f, 3.0f, 5.0f, 7.0f, 5.0f, 3.0f, 0.0f, -2.0f };

    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sampleRate;
        const double phraseTime = std::fmod (t, 2.4);
        const int note = (int) (t / 0.6) % 8;
        const bool singing = phraseTime < 1.9;

        // phrase envelope: 40 ms attack, 180 ms release
        float env = 0.0f;
        if (singing)    env = (float) std::min (1.0, phraseTime / 0.04);
        else            env = (float) std::max (0.0, 1.0 - (phraseTime - 1.9) / 0.18);

        vibrato += 2.0 * juce::MathConstants<double>::pi * 5.3 / sampleRate;
        const double hz = baseHz * std::pow (2.0, (notes[note] + 0.18 * std::sin (vibrato)) / 12.0);
        phase += hz / sampleRate;
        if (phase >= 1.0) phase -= 1.0;

        // a soft pulse: band-limited enough for a test signal
        const double pulse = std::pow (std::max (0.0, std::sin (juce::MathConstants<double>::pi * phase)), 6.0) - 0.3;
        const double noteTime = std::fmod (t, 0.6);
        const double consonant = noteTime < 0.03 ? (random.nextDouble() * 2.0 - 1.0) * 0.25 * (1.0 - noteTime / 0.03) : 0.0;
        const double source = pulse + consonant;

        double sum = 0.0;

        for (int f = 0; f < 3; ++f)
        {
            const double r = std::exp (-juce::MathConstants<double>::pi * formants[f].bw / sampleRate);
            const double c = 2.0 * r * std::cos (2.0 * juce::MathConstants<double>::pi * formants[f].hz / sampleRate);
            const double y = source * (1.0 - r) + c * y1[f] - r * r * y2[f];
            y2[f] = y1[f];
            y1[f] = y;
            sum += y * formants[f].gain;
        }

        out.left[i] = out.right[i] = (float) sum * env;
    }

    // a vocal as it usually arrives at an insert: about -20 dB RMS while singing
    double energy = 0.0;
    size_t sounding = 0;

    for (size_t i = 0; i < n; ++i)
        if (std::abs (out.left[i]) > 1.0e-5f)
        {
            energy += (double) out.left[i] * (double) out.left[i];
            ++sounding;
        }

    const float gain = sounding > 0 ? 0.1f / (float) std::sqrt (energy / (double) sounding) : 1.0f;

    for (size_t i = 0; i < n; ++i)
        out.left[i] = out.right[i] = juce::jlimit (-0.95f, 0.95f, out.left[i] * gain);

    return out;
}

inline Stereo sine (double sampleRate, double seconds, float hz, float amplitude = 0.5f)
{
    const auto n = (size_t) (sampleRate * seconds);
    Stereo out (n);

    for (size_t i = 0; i < n; ++i)
        out.left[i] = out.right[i] = amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) i / sampleRate);

    return out;
}

inline Stereo impulse (double sampleRate, double seconds, float amplitude = 0.9f)
{
    Stereo out ((size_t) (sampleRate * seconds));
    out.left[64] = out.right[64] = amplitude;
    return out;
}

inline Stereo silence (double sampleRate, double seconds)   { return Stereo ((size_t) (sampleRate * seconds)); }

inline Stereo joined (const Stereo& a, const Stereo& b)
{
    Stereo out (a.size() + b.size());
    std::copy (a.left.begin(), a.left.end(), out.left.begin());
    std::copy (a.right.begin(), a.right.end(), out.right.begin());
    std::copy (b.left.begin(), b.left.end(), out.left.begin() + (std::ptrdiff_t) a.size());
    std::copy (b.right.begin(), b.right.end(), out.right.begin() + (std::ptrdiff_t) a.size());
    return out;
}

// ---------------------------------------------------------------------------------------
/** The plug-in in a host that does nothing but feed it blocks. */
struct Host
{
    VoxShimmerProcessor processor;
    double sampleRate;
    int blockSize;
    double ppq = 0.0, bpm = 120.0;

    explicit Host (double fs = 48000.0, int block = 512) : sampleRate (fs), blockSize (block)
    {
        processor.setRateAndBufferSizeDetails (fs, block);
        processor.prepareToPlay (fs, block);
    }

    /** Every parameter at its default. */
    void init()
    {
        for (int i = 0; i < vox::kNumParams; ++i)
            processor.setReal (i, vox::info (i).def);

        processor.engine.requestReset();
    }

    bool set (const char* id, float value)
    {
        const int index = vox::paramIndex (id);

        if (index < 0)
        {
            std::printf ("      !! unknown parameter '%s'\n", id);
            return false;
        }

        processor.setReal (index, value);
        return true;
    }

    float get (const char* id) const
    {
        const int index = vox::paramIndex (id);
        return index >= 0 ? processor.getReal (index) : 0.0f;
    }

    /** Runs a signal through the plug-in. onBlock (time in seconds) may change parameters. */
    Stereo run (const Stereo& input, const std::function<void (double)>& onBlock = nullptr)
    {
        Stereo output (input.size());
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        size_t done = 0;

        while (done < input.size())
        {
            const int n = (int) std::min ((size_t) blockSize, input.size() - done);

            if (onBlock != nullptr)
                onBlock ((double) done / sampleRate);

            buffer.setSize (2, n, false, false, true);
            std::copy_n (input.left.begin() + (std::ptrdiff_t) done, n, buffer.getWritePointer (0));
            std::copy_n (input.right.begin() + (std::ptrdiff_t) done, n, buffer.getWritePointer (1));

            processor.processBlock (buffer, midi);

            std::copy_n (buffer.getReadPointer (0), n, output.left.begin() + (std::ptrdiff_t) done);
            std::copy_n (buffer.getReadPointer (1), n, output.right.begin() + (std::ptrdiff_t) done);
            done += (size_t) n;
        }

        return output;
    }
};

// ---------------------------------------------------------------------------------------
/** Magnitude spectrum (Hann window) of 2^order samples starting at 'from'. */
inline std::vector<float> spectrum (const std::vector<float>& x, size_t from, int order)
{
    const int n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) n * 2, 0.0f);

    for (int i = 0; i < n && from + (size_t) i < x.size(); ++i)
        data[(size_t) i] = x[from + (size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n));

    fft.performFrequencyOnlyForwardTransform (data.data());
    data.resize ((size_t) n / 2);
    return data;
}

/** Frequency of the strongest partial between two limits, refined by parabolic interpolation. */
inline float strongestHz (const std::vector<float>& x, size_t from, int order, double sampleRate, float lowHz, float highHz)
{
    const auto mag = spectrum (x, from, order);
    const float binHz = (float) sampleRate / (float) (1 << order);
    size_t best = 1;

    for (size_t k = (size_t) (lowHz / binHz); k < std::min (mag.size() - 1, (size_t) (highHz / binHz)); ++k)
        if (mag[k] > mag[best])
            best = k;

    const float a = std::log (std::max (1.0e-12f, mag[best - 1]));
    const float b = std::log (std::max (1.0e-12f, mag[best]));
    const float c = std::log (std::max (1.0e-12f, mag[best + 1]));
    const float offset = 0.5f * (a - c) / (a - 2.0f * b + c);
    return ((float) best + offset) * binHz;
}

/** Seconds it takes the energy of a tail to fall by 60 dB, from the slope between -5 and -25 dB
    of the backward-integrated energy (Schroeder). start = where the tail begins. */
inline float measureT60 (const std::vector<float>& x, size_t start, double sampleRate)
{
    if (start >= x.size())
        return 0.0f;

    std::vector<double> energy (x.size() - start);
    double sum = 0.0;

    for (size_t i = x.size(); i-- > start;)
    {
        sum += (double) x[i] * (double) x[i];
        energy[i - start] = sum;
    }

    if (sum <= 0.0)
        return 0.0f;

    double t5 = -1.0, t25 = -1.0;

    for (size_t i = 0; i < energy.size(); ++i)
    {
        const double db = 10.0 * std::log10 (energy[i] / sum + 1.0e-30);

        if (t5 < 0.0 && db <= -5.0)     t5 = (double) i / sampleRate;
        if (t25 < 0.0 && db <= -25.0)   { t25 = (double) i / sampleRate; break; }
    }

    if (t5 < 0.0 || t25 < 0.0)
        return 999.0f;                  // never fell that far

    return (float) ((t25 - t5) * 3.0);
}

/** How "ringy" a stretch of sound is: the ratio of the strongest partials to the typical
    one in its spectrum. Smooth noise-like tails sit around 3; a metallic tail is far above. */
inline float ringiness (const std::vector<float>& x, size_t from, int order, double sampleRate)
{
    auto mag = spectrum (x, from, order);
    const float binHz = (float) sampleRate / (float) (1 << order);
    std::vector<float> band (mag.begin() + (std::ptrdiff_t) (300.0f / binHz), mag.begin() + (std::ptrdiff_t) (5000.0f / binHz));

    // take out the overall tilt first: compare every bin with its neighbourhood
    std::vector<float> ratio;
    const int w = 24;

    for (int k = w; k + w < (int) band.size(); ++k)
    {
        double local = 0.0;

        for (int i = -w; i <= w; ++i)
            local += band[(size_t) (k + i)];

        local /= (double) (2 * w + 1);
        ratio.push_back ((float) (band[(size_t) k] / std::max (1.0e-12, local)));
    }

    std::sort (ratio.begin(), ratio.end());
    return ratio[(size_t) ((double) ratio.size() * 0.999)] / ratio[ratio.size() / 2];
}

/** Correlation of two signals, b delayed by 'lag' samples against a. */
inline float correlation (const std::vector<float>& a, const std::vector<float>& b, size_t lag, size_t from, size_t to)
{
    double ab = 0.0, aa = 0.0, bb = 0.0;

    for (size_t i = from; i < to && i + lag < b.size() && i < a.size(); ++i)
    {
        ab += (double) a[i] * (double) b[i + lag];
        aa += (double) a[i] * (double) a[i];
        bb += (double) b[i + lag] * (double) b[i + lag];
    }

    return (float) (ab / std::sqrt (std::max (1.0e-30, aa * bb)));
}

// ---------------------------------------------------------------------------------------
inline bool writeWav (const juce::File& file, const Stereo& audio, double sampleRate)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream out (file);

    if (! out.openedOk())
        return false;

    const auto frames = (juce::uint32) audio.size();
    const juce::uint32 dataBytes = frames * 4;

    out.write ("RIFF", 4);  out.writeInt ((int) (36 + dataBytes));
    out.write ("WAVE", 4);  out.write ("fmt ", 4);
    out.writeInt (16);      out.writeShort (1);     out.writeShort (2);
    out.writeInt ((int) sampleRate);
    out.writeInt ((int) sampleRate * 4);
    out.writeShort (4);     out.writeShort (16);
    out.write ("data", 4);  out.writeInt ((int) dataBytes);

    for (size_t i = 0; i < audio.size(); ++i)
    {
        out.writeShort ((short) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, audio.left[i]) * 32767.0f));
        out.writeShort ((short) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, audio.right[i]) * 32767.0f));
    }

    return true;
}

} // namespace test

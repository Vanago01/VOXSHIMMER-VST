#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Common.h"

namespace vox::dsp
{

/** FFT size for a sample rate: the same window length in milliseconds at every rate. */
inline int fftOrderFor (double sampleRate, int orderAt48k) noexcept
{
    return orderAt48k + (sampleRate > 100000.0 ? 2 : (sampleRate > 50000.0 ? 1 : 0));
}

/** An FFT with its Hann window: shared by the analysis and synthesis sides of an engine.
    Frames overlap four times. */
struct FftContext
{
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window;
    int order = 0, size = 0, hop = 0, bins = 0;
    float scale = 1.0f;         // makes analysis -> synthesis come back at unity

    void prepare (int fftOrder)
    {
        order = fftOrder;
        size = 1 << order;
        hop = size / 4;
        bins = size / 2 + 1;
        fft = std::make_unique<juce::dsp::FFT> (order);

        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) size);

        // what a forward and an inverse transform do to the level, measured rather than assumed
        std::vector<float> probe ((size_t) size * 2, 0.0f);
        probe[0] = 1.0f;
        fft->performRealOnlyForwardTransform (probe.data(), true);
        fft->performRealOnlyInverseTransform (probe.data());
        const float roundTrip = std::abs (probe[0]) > 1.0e-9f ? probe[0] : 1.0f;

        scale = 1.0f / (roundTrip * 1.5f);      // Hann squared at four overlaps sums to 1.5
    }
};

/** Collects input and says when a frame is due. */
class FrameAnalyser
{
public:
    void prepare (const FftContext& c)
    {
        ring.assign ((size_t) c.size, 0.0f);
        mask = c.size - 1;
        hop = c.hop;
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos = 0;
        count = 0;
    }

    /** Offsets the hop phase, so several engines do not all transform in the same block. */
    void setPhase (int samples) noexcept    { count = samples % std::max (1, hop); }

    bool push (float x) noexcept
    {
        ring[(size_t) pos] = x;
        pos = (pos + 1) & mask;

        if (++count >= hop)
        {
            count = 0;
            return true;
        }

        return false;
    }

    /** The spectrum of the latest frame: interleaved real and imaginary parts, bins 0 .. size/2. */
    void spectrum (float* dest, const FftContext& c) const noexcept
    {
        for (int i = 0; i < c.size; ++i)
            dest[i] = ring[(size_t) ((pos + i) & mask)] * c.window[(size_t) i];

        std::fill (dest + c.size, dest + 2 * c.size, 0.0f);
        c.fft->performRealOnlyForwardTransform (dest, true);
    }

private:
    std::vector<float> ring;
    int mask = 0, pos = 0, hop = 1, count = 0;
};

/** Turns spectra back into a signal by overlap-add. */
class OverlapAdder
{
public:
    void prepare (const FftContext& c)
    {
        ring.assign ((size_t) c.size, 0.0f);
        mask = c.size - 1;
        pos = 0;
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
    }

    /** spec: interleaved bins 0 .. size/2 in a buffer of 2 * size floats. It is destroyed. */
    void add (float* spec, const FftContext& c, float gain) noexcept
    {
        c.fft->performRealOnlyInverseTransform (spec);
        const float g = gain * c.scale;

        for (int i = 0; i < c.size; ++i)
            ring[(size_t) ((pos + i) & mask)] += spec[i] * c.window[(size_t) i] * g;
    }

    float pop() noexcept
    {
        const float v = ring[(size_t) pos];
        ring[(size_t) pos] = 0.0f;
        pos = (pos + 1) & mask;
        return v;
    }

private:
    std::vector<float> ring;
    int mask = 0, pos = 0;
};

/** Phase-vocoder analysis: for every bin its magnitude and the frequency actually present
    in it, measured from the phase advance between frames (in bins, fractional). */
struct PvAnalysis
{
    std::vector<float> mag, freq, lastPhase;

    void prepare (const FftContext& c)
    {
        mag.assign ((size_t) c.bins, 0.0f);
        freq.assign ((size_t) c.bins, 0.0f);
        lastPhase.assign ((size_t) c.bins, 0.0f);
    }

    void reset() noexcept
    {
        std::fill (mag.begin(), mag.end(), 0.0f);
        std::fill (lastPhase.begin(), lastPhase.end(), 0.0f);

        for (size_t k = 0; k < freq.size(); ++k)
            freq[k] = (float) k;
    }

    /** After this, lastPhase holds the phase of every bin in the frame just analysed. */
    void run (const float* spec, const FftContext& c) noexcept
    {
        const float expected = kTwoPi * (float) c.hop / (float) c.size;
        const float toBins = (float) c.size / (kTwoPi * (float) c.hop);

        for (int k = 0; k < c.bins; ++k)
        {
            const float re = spec[2 * k], im = spec[2 * k + 1];
            const float m = std::sqrt (re * re + im * im);
            const float ph = m > 1.0e-12f ? std::atan2 (im, re) : 0.0f;

            float d = ph - lastPhase[(size_t) k] - (float) k * expected;
            d -= kTwoPi * std::round (d * (1.0f / kTwoPi));

            mag[(size_t) k] = m;
            freq[(size_t) k] = (float) k + d * toBins;
            lastPhase[(size_t) k] = ph;
        }
    }
};

/** The peaks of a magnitude spectrum, and the stretch of bins that belongs to each. */
struct PeakMap
{
    static constexpr int kMaxPeaks = 600;

    int count = 0;
    int peak[kMaxPeaks] {}, lo[kMaxPeaks] {}, hi[kMaxPeaks] {};

    void find (const float* mag, int bins) noexcept
    {
        float top = 0.0f;
        for (int k = 1; k < bins; ++k)
            top = std::max (top, mag[k]);

        const float floorLevel = std::max (1.0e-7f, top * 1.0e-4f);
        count = 0;

        for (int k = 2; k < bins - 2 && count < kMaxPeaks; ++k)
        {
            const float m = mag[k];

            if (m > floorLevel && m > mag[k - 1] && m >= mag[k + 1] && m > mag[k - 2] && m >= mag[k + 2])
                peak[count++] = k;
        }

        for (int i = 0; i < count; ++i)
        {
            if (i == 0)
                lo[0] = 1;

            if (i == count - 1)
            {
                hi[i] = bins - 2;
                break;
            }

            int valley = peak[i] + 1;
            float lowest = mag[valley];

            for (int k = valley + 1; k < peak[i + 1]; ++k)
                if (mag[k] < lowest)
                {
                    lowest = mag[k];
                    valley = k;
                }

            hi[i] = valley;
            lo[i + 1] = valley + 1;
        }
    }
};

/** Transposes a spectrum the way a phase-locked vocoder does: every peak is moved to its
    new frequency together with the lobe of bins around it, so the phase relations inside
    the lobe - what makes it one clean partial - stay as they were. The lobe is turned by
    the frequency it was moved, hop after hop, which keeps the partial continuous.

    in / out: interleaved real and imaginary parts. The result is ADDED to out.
    trueFreq: the frequency in every bin (PvAnalysis). rotPrev / rotNow: memory, one value
    per bin; they are swapped. ratioAndGain (peakIndex, frequency, ratio&, gain&) decides
    where each peak goes. */
template <typename Decide>
inline void moveLobes (const float* in, float* out, const PeakMap& peaks, const float* trueFreq, const FftContext& ctx,
                       std::vector<float>& rotPrev, std::vector<float>& rotNow, Decide&& ratioAndGain) noexcept
{
    const int bins = ctx.bins;
    const float advance = kTwoPi * (float) ctx.hop / (float) ctx.size;
    const float limit = (float) (bins - 3);

    for (int p = 0; p < peaks.count; ++p)
    {
        const int kp = peaks.peak[p];
        float fp = trueFreq[kp];

        if (std::abs (fp - (float) kp) > 1.5f)
            fp = (float) kp;

        float ratio = 1.0f, gain = 1.0f;
        ratioAndGain (p, fp, ratio, gain);

        const float shift = fp * (ratio - 1.0f);
        const float centre = fp * ratio;

        float rot = rotPrev[(size_t) kp] + advance * shift;
        rot -= kTwoPi * std::round (rot * (1.0f / kTwoPi));

        const int lo = peaks.lo[p], hi = peaks.hi[p];

        for (int k = lo; k <= hi; ++k)
            rotNow[(size_t) k] = rot;

        if (centre < 1.0f || centre >= limit || gain <= 0.0f)
            continue;

        const float cr = std::cos (rot) * gain, sr = std::sin (rot) * gain;

        // The whole lobe moves by the same distance: so many whole bins, and a fraction that
        // is shared out between two neighbours.
        const float whole = std::floor (shift);
        const int step = (int) whole;
        const float a = shift - whole;

        // the bins of the lobe that land inside the spectrum
        const int first = std::max (lo, (int) std::ceil (1.0f - shift));
        const int last = std::min (hi, (int) std::ceil (limit - shift) - 1);

        // Every destination bin is written exactly once: it takes the larger share of the
        // source bin above it and the smaller share of the one before. (Written this way on
        // purpose. The obvious form - each source bin adding to two neighbours, so that
        // successive steps read and write the same place - is turned into wrong code by
        // GCC 15's vectoriser.)
        float beforeR = 0.0f, beforeI = 0.0f;

        for (int k = first; k <= last + 1; ++k)
        {
            float yr = 0.0f, yi = 0.0f;

            if (k <= last)
            {
                // (bins alternate in sign because the window sits in the middle of the frame:
                //  taken out here and put back at the destination, so that neighbours can be blended)
                const float sign = (k & 1) ? -1.0f : 1.0f;
                const float re = in[2 * k] * sign, im = in[2 * k + 1] * sign;
                yr = re * cr - im * sr;
                yi = re * sr + im * cr;
            }

            const int d = k + step;
            const float sd = (d & 1) ? -1.0f : 1.0f;

            out[2 * d]     += sd * ((1.0f - a) * yr + a * beforeR);
            out[2 * d + 1] += sd * ((1.0f - a) * yi + a * beforeI);

            beforeR = yr;
            beforeI = yi;
        }
    }

    std::swap (rotPrev, rotNow);
}

// =======================================================================================
/** Engine 2: spectral shimmer.

    Works on the partials of the voice rather than on its waveform. Every bin has a level
    that is "held": new sound comes in through the smear, old sound rings out as slowly as
    SUSTAIN says, and a frozen band keeps what it has for good. A bin that is no longer fed
    by the voice goes on turning at the frequency it last had, so a held note stays a note.

    What is held can then be moved (shift, a frequency-dependent stretch, random
    redistribution), doubled an octave and a twelfth up, animated band by band, and have
    its phases dissolved - at full diffusion what is left of a sung note is its colour,
    sustained like breath. With everything at rest the voice passes unchanged.

    A freeze that is switched on before there is anything to hold (a preset that loads with
    a band already frozen) waits for the first sound, lets it arrive completely, and holds
    that - not the faint first instant of it. */
class SpectralShimmer
{
public:
    static constexpr int kBands = 4, kMotionBands = 32, kDisplayBins = 96;

    struct Settings
    {
        bool  freeze = false;
        bool  bandFreeze[kBands] { false, false, false, false };
        float sustain = 0.3f, smear = 0.1f;         // 0 .. 1
        float shiftSemitones = 0.0f;
        float stretch = 0.0f;                       // -1 .. 1
        float scatter = 0.0f, harmonics = 0.0f, diffusion = 0.25f;
        float motion = 0.25f, motionRateHz = 0.3f;
        float brightness = 0.0f;                    // -1 .. 1
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        ctx.prepare (fftOrderFor (sampleRate, 12));
        binHz = fs / (float) ctx.size;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = chans[ch];
            c.analyser.prepare (ctx);
            c.adder.prepare (ctx);
            c.pv.prepare (ctx);
            c.hold.assign ((size_t) ctx.bins, 0.0f);
            c.holdFreq.assign ((size_t) ctx.bins, 0.0f);
            c.theta.assign ((size_t) ctx.bins, 0.0f);

            for (auto& r : c.rot)
                r.assign ((size_t) ctx.bins, 0.0f);

            c.rng = Rng ((uint32_t) (0x51ED270Bu + (uint32_t) ch * 977u));

            for (int b = 0; b < kMotionBands; ++b)
            {
                c.motionPhase[b] = kTwoPi * c.rng.uni();
                c.motionRate[b] = 0.5f + c.rng.uni();
                c.motionGain[b] = 1.0f;
                c.scatterNow[b] = c.scatterTarget[b] = 0.0f;
            }
        }

        spec.assign ((size_t) ctx.size * 2, 0.0f);
        work.assign ((size_t) ctx.size * 2, 0.0f);
        bandOfBin.assign ((size_t) ctx.bins, 0);
        motionBandOfBin.assign ((size_t) ctx.bins, 0.0f);

        static constexpr float edges[kBands - 1] { 250.0f, 1200.0f, 5000.0f };
        const float logLo = std::log (40.0f), logHi = std::log (18000.0f);

        for (int k = 0; k < ctx.bins; ++k)
        {
            const float hz = (float) k * binHz;
            int band = 0;
            while (band < kBands - 1 && hz >= edges[band]) ++band;
            bandOfBin[(size_t) k] = band;

            const float pos = (std::log (std::max (40.0f, hz)) - logLo) / (logHi - logLo);
            motionBandOfBin[(size_t) k] = clampf (pos, 0.0f, 1.0f) * (float) (kMotionBands - 1);
        }

        // a band counts as holding something once it carries what a -80 dB tone would
        const float quiet = 1.0e-4f * (float) ctx.size * 0.25f;
        caughtThreshold = quiet * quiet;

        for (auto& d : display)
            d.store (0.0f, std::memory_order_relaxed);

        reset();
    }

    void reset() noexcept
    {
        for (auto& c : chans)
        {
            c.analyser.reset();
            c.adder.reset();
            c.pv.reset();
            std::fill (c.hold.begin(), c.hold.end(), 0.0f);
            std::fill (c.theta.begin(), c.theta.end(), 0.0f);

            for (auto& r : c.rot)
                std::fill (r.begin(), r.end(), 0.0f);

            for (size_t k = 0; k < c.holdFreq.size(); ++k)
                c.holdFreq[k] = (float) k;

            for (int band = 0; band < kBands; ++band)
            {
                c.caught[band] = c.taking[band] = c.wasWanted[band] = false;
                c.arming[band] = 0;
                c.lastLive[band] = 0.0f;
            }
        }

        chans[1].analyser.setPhase (ctx.hop / 2);       // the two channels transform in different blocks
    }

    void setSettings (const Settings& s) noexcept   { settings = s; }
    int getLatencySamples() const noexcept           { return ctx.size; }

    /** What the engine is holding right now, on a logarithmic frequency axis, for the display. */
    float getDisplayBin (int i) const noexcept      { return display[(size_t) std::clamp (i, 0, kDisplayBins - 1)].load (std::memory_order_relaxed); }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        for (int n = 0; n < numSamples; ++n)
        {
            if (chans[0].analyser.push (inL[n]))    frame (chans[0], true);
            if (chans[1].analyser.push (inR[n]))    frame (chans[1], false);

            outL[n] = chans[0].adder.pop();
            outR[n] = chans[1].adder.pop();
        }
    }

private:
    struct Channel
    {
        FrameAnalyser analyser;
        OverlapAdder adder;
        PvAnalysis pv;
        PeakMap peaks;
        std::vector<float> hold, holdFreq, theta;
        std::vector<float> rot[6];
        float motionPhase[kMotionBands] {}, motionRate[kMotionBands] {}, motionGain[kMotionBands] {};
        float scatterNow[kMotionBands] {}, scatterTarget[kMotionBands] {};
        bool caught[kBands] {}, taking[kBands] {}, wasWanted[kBands] {};
        int arming[kBands] {};
        float lastLive[kBands] {};
        Rng rng;
    };

    void frame (Channel& c, bool publish) noexcept
    {
        const auto& s = settings;
        float* v = spec.data();
        c.analyser.spectrum (v, ctx);
        c.pv.run (v, ctx);

        const int bins = ctx.bins;
        const float hopSeconds = (float) ctx.hop / fs;
        const float advance = kTwoPi * (float) ctx.hop / (float) ctx.size;
        const float* mag = c.pv.mag.data();
        const float* freq = c.pv.freq.data();
        const float* phase = c.pv.lastPhase.data();

        // ---- a freeze holds a band from the moment there is something in it
        {
            float heldEnergy[kBands] {}, liveEnergy[kBands] {};

            for (int k = 1; k < bins; ++k)
            {
                const int band = bandOfBin[(size_t) k];
                heldEnergy[band] += c.hold[(size_t) k] * c.hold[(size_t) k];
                liveEnergy[band] += mag[k] * mag[k];
            }

            const int overlap = ctx.size / ctx.hop;

            for (int band = 0; band < kBands; ++band)
            {
                const bool wanted = s.freeze || s.bandFreeze[band];
                c.taking[band] = false;

                if (! wanted)
                {
                    c.caught[band] = false;
                    c.arming[band] = 0;
                }
                else if (c.caught[band])
                {
                    if (heldEnergy[band] <= caughtThreshold)            // nothing left of it: wait for the next sound
                        c.caught[band] = false;
                }
                else if (! c.wasWanted[band] && heldEnergy[band] > caughtThreshold)
                {
                    c.caught[band] = true;                              // switched on over a sound: held as it is
                }
                else if (liveEnergy[band] > caughtThreshold)
                {
                    // switched on in silence, and now a sound arrives: it is let in until it has
                    // arrived completely - the window is full of it and it has stopped growing
                    const int frames = ++c.arming[band];
                    const bool settled = liveEnergy[band] <= c.lastLive[band] * 1.1f;

                    if ((frames > overlap && settled) || frames > overlap * 5)
                    {
                        c.caught[band] = true;
                        c.arming[band] = 0;
                    }
                    else
                    {
                        c.taking[band] = true;
                    }
                }
                else
                {
                    c.arming[band] = 0;
                }

                c.wasWanted[band] = wanted;
                c.lastLive[band] = liveEnergy[band];
            }
        }

        // ---- what is held: new energy comes in through the smear, old energy rings out
        const float attack = 1.0f - 0.97f * clamp01 (s.smear);
        const float t60 = 0.05f * std::pow (400.0f, clamp01 (s.sustain));
        const float decay = std::pow (10.0f, -3.0f * hopSeconds / t60);

        v[0] = v[1] = 0.0f;

        for (int k = 1; k < bins; ++k)
        {
            float h = c.hold[(size_t) k];
            const float m = mag[k];
            bool alive = false;

            const int band = bandOfBin[(size_t) k];

            if (! c.caught[band])
            {
                if (m > h)  h += (c.taking[band] ? 1.0f : attack) * (m - h);
                else        h = std::max (m, h * decay);

                alive = m > 0.5f * h && m > 1.0e-12f;
                c.hold[(size_t) k] = h;
            }

            if (alive)
            {
                // fed by the voice: the voice itself, at the held level
                const float g = h / m;
                v[2 * k] *= g;
                v[2 * k + 1] *= g;
                c.holdFreq[(size_t) k] = freq[k];
                c.theta[(size_t) k] = phase[k];
            }
            else
            {
                // on its own: carries on at the frequency it last had
                float th = c.theta[(size_t) k] + advance * c.holdFreq[(size_t) k];
                th -= kTwoPi * std::floor (th * (1.0f / kTwoPi));
                c.theta[(size_t) k] = th;

                if (h > 1.0e-9f)
                {
                    v[2 * k] = h * std::cos (th);
                    v[2 * k + 1] = h * std::sin (th);
                }
                else
                {
                    v[2 * k] = v[2 * k + 1] = 0.0f;
                }
            }
        }

        // ---- slow movement: every band breathes at its own pace, and drifts in frequency
        const float motion = clamp01 (s.motion);
        const float motionAdvance = kTwoPi * clampf (s.motionRateHz, 0.01f, 10.0f) * hopSeconds;
        const float scatter = clamp01 (s.scatter);

        for (int b = 0; b < kMotionBands; ++b)
        {
            c.motionPhase[b] += motionAdvance * c.motionRate[b];
            if (c.motionPhase[b] > kTwoPi) c.motionPhase[b] -= kTwoPi;

            const float wave = std::sin (c.motionPhase[b]) + 0.5f * std::sin (2.31f * c.motionPhase[b] + 1.3f);
            c.motionGain[b] = std::exp (motion * 0.9f * wave);                  // about +-12 dB at full

            if (c.rng.uni() < hopSeconds * 1.5f)
                c.scatterTarget[b] = c.rng.bi();

            c.scatterNow[b] += 0.08f * (c.scatterTarget[b] - c.scatterNow[b]);
        }

        // ---- moving the partials
        const float ratio = semitonesToRatio (clampf (s.shiftSemitones, -36.0f, 36.0f));
        const float sigma = 0.5f * clampf (s.stretch, -1.0f, 1.0f);
        const float pivot = 1000.0f / binHz;
        const bool warped = std::abs (sigma) > 1.0e-4f;
        const bool moving = std::abs (ratio - 1.0f) > 1.0e-4f || warped || scatter > 0.0f;
        const float harm = clamp01 (s.harmonics);
        float* out = work.data();

        const auto ratioAt = [&] (float fp)
        {
            float r = ratio;

            if (warped)
                r *= std::pow (std::max (0.02f, fp / pivot), sigma);

            if (scatter > 0.0f)
            {
                const float mb = motionBandOfBin[(size_t) std::clamp ((int) fp, 0, bins - 1)];
                const int b0 = (int) mb;
                const int b1 = std::min (kMotionBands - 1, b0 + 1);
                r *= 1.0f + scatter * 0.35f * lerp (c.scatterNow[b0], c.scatterNow[b1], mb - (float) b0);
            }

            return r;
        };

        if (moving || harm > 0.0f)
            c.peaks.find (c.hold.data(), bins);

        if (moving)
        {
            std::fill (out, out + 2 * bins, 0.0f);
            moveLobes (v, out, c.peaks, c.holdFreq.data(), ctx, c.rot[0], c.rot[1],
                       [&] (int, float fp, float& r, float&) { r = ratioAt (fp); });
        }
        else
        {
            std::copy (v, v + 2 * bins, out);
        }

        if (harm > 0.0f)        // the octave and the twelfth of everything that sounds
        {
            moveLobes (v, out, c.peaks, c.holdFreq.data(), ctx, c.rot[2], c.rot[3],
                       [&] (int, float fp, float& r, float& g) { r = 2.0f * ratioAt (fp); g = 0.7f * harm; });
            moveLobes (v, out, c.peaks, c.holdFreq.data(), ctx, c.rot[4], c.rot[5],
                       [&] (int, float fp, float& r, float& g) { r = 3.0f * ratioAt (fp); g = 0.45f * harm; });
        }

        // ---- colour, movement and the dissolving of phases
        const float tilt = 0.6f * clampf (s.brightness, -1.0f, 1.0f);
        const bool tilted = std::abs (tilt) > 1.0e-4f;
        const float diffusion = clamp01 (s.diffusion);

        out[0] = out[1] = 0.0f;

        if (motion > 0.0f || tilted || diffusion > 0.0f)
            for (int j = 1; j < bins; ++j)
            {
                float re = out[2 * j], im = out[2 * j + 1];

                if (re == 0.0f && im == 0.0f)
                    continue;

                float g = 1.0f;

                if (motion > 0.0f)
                {
                    const float mb = motionBandOfBin[(size_t) j];
                    const int b0 = (int) mb;
                    const int b1 = std::min (kMotionBands - 1, b0 + 1);
                    g *= lerp (c.motionGain[b0], c.motionGain[b1], mb - (float) b0);
                }

                if (tilted)
                    g *= clampf (std::pow ((float) j / pivot, tilt), 0.05f, 8.0f);

                re *= g;
                im *= g;

                if (diffusion > 0.0f)
                {
                    const float angle = diffusion * kPi * c.rng.bi();
                    const float cs = std::cos (angle), sn = std::sin (angle);
                    const float nr = re * cs - im * sn;
                    im = re * sn + im * cs;
                    re = nr;
                }

                out[2 * j] = re;
                out[2 * j + 1] = im;
            }

        out[2 * (bins - 1) + 1] = 0.0f;

        if (publish)
            publishDisplay (out);

        c.adder.add (out, ctx, 1.0f + diffusion);       // dissolved phases add up 6 dB lower
    }

    void publishDisplay (const float* out) noexcept
    {
        const float logLo = std::log (50.0f), logHi = std::log (16000.0f);
        const float norm = 4.0f / (float) ctx.size;

        for (int i = 0; i < kDisplayBins; ++i)
        {
            const float lo = std::exp (lerp (logLo, logHi, ((float) i - 0.5f) / (float) (kDisplayBins - 1)));
            const float hi = std::exp (lerp (logLo, logHi, ((float) i + 0.5f) / (float) (kDisplayBins - 1)));
            const int k0 = std::clamp ((int) (lo / binHz), 1, ctx.bins - 2);
            const int k1 = std::clamp ((int) (hi / binHz) + 1, k0 + 1, ctx.bins - 1);
            float loudest = 0.0f;

            for (int k = k0; k < k1; ++k)
                loudest = std::max (loudest, out[2 * k] * out[2 * k] + out[2 * k + 1] * out[2 * k + 1]);

            display[(size_t) i].store (std::sqrt (loudest) * norm, std::memory_order_relaxed);
        }
    }

    float fs = 48000.0f, binHz = 11.7f, caughtThreshold = 1.0e-6f;
    FftContext ctx;
    Settings settings;
    Channel chans[2];
    std::vector<float> spec, work, motionBandOfBin;
    std::vector<int> bandOfBin;
    std::array<std::atomic<float>, kDisplayBins> display;
};

// =======================================================================================
/** FROZEN UNIVERSE: catches the spectrum of the wet signal and sustains it for as long as
    FREEZE is held - a long window and fresh random phases in every frame, so the texture
    never loops and never buzzes. Everything else keeps running: you sing over it.

    Snapshot holds the moment FREEZE was pressed; Gather keeps collecting what follows. */
class FrozenUniverse
{
public:
    static constexpr int kMotionBands = 24, kDisplayBins = 96;

    struct Settings
    {
        bool  frozen = false;
        bool  gather = false;
        float sustain = 1.0f;           // 0 .. 1; 1 never fades
        float releaseSeconds = 2.0f;
        float pitchSemitones = 0.0f;
        float motion = 0.3f;
        float level = 1.0f;
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        ctx.prepare (fftOrderFor (sampleRate, 13));
        binHz = fs / (float) ctx.size;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = chans[ch];
            c.analyser.prepare (ctx);
            c.adder.prepare (ctx);
            c.recent.assign ((size_t) ctx.bins, 0.0f);
            c.frozen.assign ((size_t) ctx.bins, 0.0f);
            c.rng = Rng ((uint32_t) (0xA341316Cu + (uint32_t) ch * 131u));

            for (int b = 0; b < kMotionBands; ++b)
            {
                c.motionPhase[b] = kTwoPi * c.rng.uni();
                c.motionRate[b] = 0.4f + 1.2f * c.rng.uni();
                c.motionGain[b] = 1.0f;
            }
        }

        spec.assign ((size_t) ctx.size * 2, 0.0f);
        motionBandOfBin.assign ((size_t) ctx.bins, 0.0f);

        const float logLo = std::log (40.0f), logHi = std::log (18000.0f);

        for (int k = 0; k < ctx.bins; ++k)
        {
            const float pos = (std::log (std::max (40.0f, (float) k * binHz)) - logLo) / (logHi - logLo);
            motionBandOfBin[(size_t) k] = clampf (pos, 0.0f, 1.0f) * (float) (kMotionBands - 1);
        }

        for (auto& d : display)
            d.store (0.0f, std::memory_order_relaxed);

        reset();
    }

    void reset() noexcept
    {
        for (auto& c : chans)
        {
            c.analyser.reset();
            c.adder.reset();
            std::fill (c.recent.begin(), c.recent.end(), 0.0f);
            std::fill (c.frozen.begin(), c.frozen.end(), 0.0f);
        }

        chans[1].analyser.setPhase (ctx.hop / 2);
        gate = 0.0f;
        wasFrozen = false;
        driftPhase = 0.0f;
    }

    void setSettings (const Settings& s) noexcept   { settings = s; }

    /** 0 = nothing held, 1 = a texture at full level. */
    float getGate() const noexcept                  { return gate; }
    float getDisplayBin (int i) const noexcept      { return display[(size_t) std::clamp (i, 0, kDisplayBins - 1)].load (std::memory_order_relaxed); }

    /** Listens to inL / inR and writes the frozen texture (and nothing else) to outL / outR. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        const auto& s = settings;

        if (s.frozen && ! wasFrozen)
            for (auto& c : chans)
                std::copy (c.recent.begin(), c.recent.end(), c.frozen.begin());     // the moment itself

        wasFrozen = s.frozen;

        const float riseStep = 1.0f / (0.25f * fs);
        const float fallStep = 1.0f / (std::max (0.05f, s.releaseSeconds) * fs);

        for (int n = 0; n < numSamples; ++n)
        {
            if (chans[0].analyser.push (inL[n]))    frame (chans[0], true);
            if (chans[1].analyser.push (inR[n]))    frame (chans[1], false);

            gate = s.frozen ? std::min (1.0f, gate + riseStep) : std::max (0.0f, gate - fallStep);

            const float g = gate * gate * (3.0f - 2.0f * gate) * s.level;
            outL[n] = chans[0].adder.pop() * g;
            outR[n] = chans[1].adder.pop() * g;
        }
    }

private:
    struct Channel
    {
        FrameAnalyser analyser;
        OverlapAdder adder;
        std::vector<float> recent, frozen;
        float motionPhase[kMotionBands] {}, motionRate[kMotionBands] {}, motionGain[kMotionBands] {};
        Rng rng;
    };

    void frame (Channel& c, bool first) noexcept
    {
        const auto& s = settings;
        const int bins = ctx.bins;
        const float hopSeconds = (float) ctx.hop / fs;
        const bool sounding = s.frozen || gate > 0.0f;

        // ---- listen: a short average of the wet signal, ready to be caught
        c.analyser.spectrum (spec.data(), ctx);

        const float t60 = 3.0f * std::pow (40.0f, clamp01 (s.sustain));
        const float fade = s.sustain >= 0.995f ? 1.0f : std::pow (10.0f, -3.0f * hopSeconds / t60);

        for (int k = 0; k < bins; ++k)
        {
            const float re = spec[(size_t) (2 * k)], im = spec[(size_t) (2 * k + 1)];
            const float m = std::sqrt (re * re + im * im);
            c.recent[(size_t) k] += 0.35f * (m - c.recent[(size_t) k]);

            if (sounding)
            {
                float f = c.frozen[(size_t) k] * fade;

                if (s.frozen && s.gather)
                    f = std::max (f, m);

                c.frozen[(size_t) k] = f;
            }
        }

        if (! sounding)
            return;

        // ---- sound: the held spectrum, moved and breathing, with new phases every frame
        const float motion = clamp01 (s.motion);

        if (first)
        {
            driftPhase += kTwoPi * 0.07f * hopSeconds;
            if (driftPhase > kTwoPi) driftPhase -= kTwoPi;
        }

        const float drift = motion * 0.12f * std::sin (driftPhase + (first ? 0.0f : 1.7f));        // semitones
        const float ratio = semitonesToRatio (clampf (s.pitchSemitones, -24.0f, 24.0f) + drift);

        for (int b = 0; b < kMotionBands; ++b)
        {
            c.motionPhase[b] += kTwoPi * 0.11f * hopSeconds * c.motionRate[b];
            if (c.motionPhase[b] > kTwoPi) c.motionPhase[b] -= kTwoPi;

            const float wave = std::sin (c.motionPhase[b]) + 0.5f * std::sin (2.17f * c.motionPhase[b] + 0.7f);
            c.motionGain[b] = std::exp (motion * 0.8f * wave);
        }

        float* out = spec.data();
        out[0] = out[1] = 0.0f;
        const float limit = (float) (bins - 2);

        for (int j = 1; j < bins; ++j)
        {
            const float src = (float) j / ratio;
            float m = 0.0f;

            if (src >= 1.0f && src < limit)
            {
                const int i = (int) src;
                m = lerp (c.frozen[(size_t) i], c.frozen[(size_t) i + 1], src - (float) i);
            }

            if (m < 1.0e-9f)
            {
                out[2 * j] = out[2 * j + 1] = 0.0f;
                continue;
            }

            const float mb = motionBandOfBin[(size_t) j];
            const int b0 = (int) mb;
            const int b1 = std::min (kMotionBands - 1, b0 + 1);
            m *= lerp (c.motionGain[b0], c.motionGain[b1], mb - (float) b0);

            const float ph = kPi * c.rng.bi();
            out[2 * j] = m * std::cos (ph);
            out[2 * j + 1] = m * std::sin (ph);
        }

        out[2 * (bins - 1) + 1] = 0.0f;

        if (first)
        {
            const float logLo = std::log (50.0f), logHi = std::log (16000.0f);
            const float norm = 4.0f / (float) ctx.size;

            for (int i = 0; i < kDisplayBins; ++i)
            {
                const float lo = std::exp (lerp (logLo, logHi, ((float) i - 0.5f) / (float) (kDisplayBins - 1)));
                const float hi = std::exp (lerp (logLo, logHi, ((float) i + 0.5f) / (float) (kDisplayBins - 1)));
                const int k0 = std::clamp ((int) (lo / binHz / ratio), 1, bins - 2);
                const int k1 = std::clamp ((int) (hi / binHz / ratio) + 1, k0 + 1, bins - 1);
                float loudest = 0.0f;

                for (int k = k0; k < k1; ++k)
                    loudest = std::max (loudest, c.frozen[(size_t) k]);

                display[(size_t) i].store (loudest * norm, std::memory_order_relaxed);
            }
        }

        c.adder.add (out, ctx, 2.0f);
    }

    float fs = 48000.0f, binHz = 5.86f, gate = 0.0f, driftPhase = 0.0f;
    bool wasFrozen = false;
    FftContext ctx;
    Settings settings;
    Channel chans[2];
    std::vector<float> spec, motionBandOfBin;
    std::array<std::atomic<float>, kDisplayBins> display;
};

} // namespace vox::dsp

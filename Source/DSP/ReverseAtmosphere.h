#pragma once

#include "Common.h"

namespace vox::dsp
{

/** Seconds of audio the reverse and granular engines remember. Chosen so the memory is an
    exact power of two at 48, 96 and 192 kHz. */
constexpr float kTextureSeconds = 10.9f;

/** Engine 4: reverse atmosphere.

    The voice is smeared through a short diffuser and recorded. Up to six overlapping
    streams play that recording backwards, each under a swell-shaped envelope: the sound
    arrives before its cause. Streams can be transposed, doubled an octave up (reverse
    shimmer), fed back into the recording (reverse delay), locked to the host tempo, and
    frozen - then they keep turning the same moment over.

    Every stream has its own place in the cycle, and DENSITY only decides how much of each
    is heard: turning it brings streams in and out, it never moves one that is sounding.
    Whatever else changes - pitch, envelope, smear, feedback - is followed, not jumped to,
    and the recording fades out and back in around a freeze, so the memory has no seam. */
class ReverseAtmosphere
{
public:
    static constexpr int kStreams = 6, kDiffusers = 4;

    /** Where in the cycle each stream begins its pass. The first two, and the first four,
        are evenly spread. */
    static constexpr float kOffsets[kStreams] { 0.0f, 0.5f, 0.25f, 0.75f, 0.125f, 0.625f };

    struct Settings
    {
        float lengthMs = 800.0f;
        float density = 2.0f;               // 1 .. 6 overlapping streams
        float pitchSemitones = 0.0f;
        float attack = 0.85f, release = 0.08f;
        float feedback = 0.0f;
        float smear = 0.4f;
        float shimmer = 0.0f;
        bool  freeze = false;
        float syncPhase = -1.0f;            // 0 .. 1 when locked to the host, otherwise negative
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        const int size = (int) (kTextureSeconds * fs);

        for (auto& b : buffer)
            b.prepare (size);

        usable = (float) buffer[0].capacity() - 256.0f;

        static constexpr float times[kDiffusers] { 7.3f, 11.9f, 17.1f, 23.3f };

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kDiffusers; ++i)
            {
                const int len = (int) (times[i] * (ch == 0 ? 1.0f : 1.07f) * 0.001f * fs);
                diffuser[ch][i].prepare (len + 8);
                diffLen[ch][i] = std::max (2, len);
            }

        for (auto& d : dc)
            d.prepare (fs);

        gainGlide.setTime (0.05f, fs);
        slew = 1.0f - std::exp (-1.0f / (0.03f * fs));
        recStep = 1.0f / (0.010f * fs);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : buffer)      b.clear();
        for (auto& ch : diffuser)   for (auto& d : ch) d.clear();
        for (auto& d : dc)          d.reset();

        master = 0.0;
        fbL = fbR = 0.0f;
        recordedSeconds = 0.0f;
        recGain = 1.0f;
        wasHolding = false;
        started = false;            // the next settings are taken as they are

        for (auto& st : streams)
        {
            st.lastPhase = 2.0f;    // every stream starts a new pass on its first sample
            st.pos = 0.0;
            st.gain = 0.0f;
        }
    }

    void setSettings (const Settings& s) noexcept   { settings = s; }

    /** Where stream 0 is in its pass (0 .. 1), for the display. */
    float getPhase() const noexcept     { return (float) master; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        const auto& s = settings;

        // a freeze only takes hold once there is something in the memory to keep
        float blockPeak = 0.0f;
        for (int n = 0; n < numSamples; ++n)
            blockPeak = std::max (blockPeak, std::max (std::abs (inL[n]), std::abs (inR[n])));

        const bool holding = s.freeze && recordedSeconds > 0.25f;

        if (! holding && blockPeak > 0.002f)
            recordedSeconds += (float) numSamples / fs;

        if (wasHolding && ! holding)
            for (auto& ch : diffuser)           // what the smear still remembers is from before the freeze
                for (auto& d : ch)
                    d.clear();

        wasHolding = holding;

        const float ratioWanted = semitonesToRatio (clampf (s.pitchSemitones, -24.0f, 24.0f));
        const float shimmerWanted = clamp01 (s.shimmer);
        const float fastest = shimmerWanted > 0.0f ? ratioWanted * 2.0f : ratioWanted;

        // a pass may only reach as far back as the memory goes
        float length = clampf (s.lengthMs, 20.0f, 8000.0f) * 0.001f * fs;
        while (length * (1.0f + fastest) > usable && length > 0.05f * fs)
            length *= 0.5f;

        const float density = clampf (s.density, 1.0f, (float) kStreams);
        const float relWanted = 0.005f + 0.6f * clamp01 (s.release);
        const float attWanted = 0.005f + (0.985f - relWanted) * clamp01 (s.attack);
        const float average = 0.5f * attWanted + (1.0f - attWanted - relWanted) + 0.5f * relWanted;
        const float norm = 1.0f / std::sqrt (std::max (1.0f, density * average));

        const float smearWanted = 0.72f * clamp01 (s.smear);
        const float feedbackWanted = clampf (s.feedback, 0.0f, 0.95f);
        const double inc = 1.0 / (double) length;

        if (! started)
        {
            started = true;
            ratio = ratioWanted;
            shimmer = shimmerWanted;
            att = attWanted;
            rel = relWanted;
            smear = smearWanted;
            feedback = feedbackWanted;
            gainGlide.snap (norm);

            for (int i = 0; i < kStreams; ++i)
                streams[i].gain = clamp01 (density - (float) i);
        }

        // ---- stay with the host when asked to
        if (s.syncPhase >= 0.0f)
        {
            double error = (double) s.syncPhase - master;
            error -= std::round (error);
            master += std::abs (error) > 0.02 ? error : 0.2 * error;
            master -= std::floor (master);
        }

        for (int n = 0; n < numSamples; ++n)
        {
            ratio += slew * (ratioWanted - ratio);
            shimmer += slew * (shimmerWanted - shimmer);
            att += slew * (attWanted - att);
            rel += slew * (relWanted - rel);
            smear += slew * (smearWanted - smear);
            feedback += slew * (feedbackWanted - feedback);

            // ---- record: smeared input plus what the streams send back. Around a freeze the
            //      recording fades out and in again, so the memory never holds a cut.
            recGain = holding ? std::max (0.0f, recGain - recStep) : std::min (1.0f, recGain + recStep);

            if (recGain > 0.0f)
            {
                float xL = inL[n] + fbL, xR = inR[n] + fbR;

                for (int i = 0; i < kDiffusers; ++i)
                {
                    xL = allpass (diffuser[0][i], diffLen[0][i], xL, smear);
                    xR = allpass (diffuser[1][i], diffLen[1][i], xR, smear);
                }

                buffer[0].write (xL * recGain);
                buffer[1].write (xR * recGain);
            }

            master += inc;
            if (master >= 1.0) master -= 1.0;

            const int newest = buffer[0].writeIndex() - 2;
            float l = 0.0f, r = 0.0f;

            for (int i = 0; i < kStreams; ++i)
            {
                auto& st = streams[i];
                float ph = (float) master + kOffsets[i];
                if (ph >= 1.0f) ph -= 1.0f;

                if (ph < st.lastPhase)
                {
                    st.start = newest;      // a new pass begins at the present and walks into the past
                    st.pos = 0.0;
                }

                st.lastPhase = ph;

                // how much of this stream DENSITY asks for
                st.gain += slew * (clamp01 (density - (float) i) - st.gain);

                if (st.gain > 1.0e-5f)
                {
                    float env = std::min (ph / att, (1.0f - ph) / rel);
                    env = env >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos (kPi * std::max (0.0f, env));

                    const double address = (double) st.start - st.pos;
                    float sl = buffer[0].atHermite (address);
                    float sr = buffer[1].atHermite (address);

                    if (shimmer > 1.0e-5f)
                    {
                        const double high = (double) st.start - 2.0 * st.pos;
                        sl += shimmer * buffer[0].atHermite (high);
                        sr += shimmer * buffer[1].atHermite (high);
                    }

                    // alternate streams lean left and right a little
                    const float lean = (i & 1) ? 0.82f : 1.0f;
                    const float g = env * st.gain;
                    l += sl * g * lean;
                    r += sr * g * (1.82f - lean);
                }

                st.pos += (double) ratio;
            }

            const float g = gainGlide.next (norm);
            l *= g;
            r *= g;

            fbL = softSat (dc[0].process (l) * feedback);
            fbR = softSat (dc[1].process (r) * feedback);

            outL[n] = l;
            outR[n] = r;
        }
    }

private:
    struct Stream
    {
        int start = 0;
        double pos = 0.0;           // how far into the past this pass has walked, in samples
        float lastPhase = 2.0f, gain = 0.0f;
    };

    static float allpass (DelayBuffer& d, int len, float x, float g) noexcept
    {
        const float z = d.readInt (len);
        const float w = x - g * z;
        d.write (w);
        return z + g * w;
    }

    float fs = 48000.0f, usable = 0.0f, fbL = 0.0f, fbR = 0.0f, recordedSeconds = 0.0f;
    float slew = 0.001f, recStep = 0.002f, recGain = 1.0f;
    float ratio = 1.0f, shimmer = 0.0f, att = 0.85f, rel = 0.05f, smear = 0.3f, feedback = 0.0f;
    bool started = false, wasHolding = false;
    double master = 0.0;
    Settings settings;
    DelayBuffer buffer[2], diffuser[2][kDiffusers];
    int diffLen[2][kDiffusers] {};
    DcBlocker dc[2];
    Glide gainGlide;
    Stream streams[kStreams];
};

} // namespace vox::dsp

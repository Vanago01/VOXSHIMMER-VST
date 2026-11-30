#include "Panels.h"
#include "../Presets/FactoryPresets.h"

namespace vox::ui
{

namespace
{
    constexpr float kRow1 = 84.0f, kRow2 = 178.0f;          // where the dials of the two rows sit
    constexpr float kStep = 73.0f;                          // from one dial to the next

    struct Item { int param; const char* label; };

    float heightOf (float magnitude)        // -84 dB .. -12 dB
    {
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (magnitude, -120.0f) + 84.0f) / 72.0f);
    }

    float logPlace (float hz, float lowHz, float highHz)
    {
        return std::log (juce::jmax (lowHz, hz) / lowHz) / std::log (highHz / lowHz);
    }

    void screenTitle (juce::Graphics& g, juce::Rectangle<float> screen, const juce::String& text)
    {
        g.setFont (capsFont (8.8f));
        g.setColour (col::starFaint);
        g.drawText (text, screen.reduced (10.0f, 7.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    }

    juce::ColourGradient across (juce::Rectangle<float> area, float alpha)
    {
        juce::ColourGradient grad (col::pink.withAlpha (alpha), area.getX(), 0.0f, col::spectrum (1.0f).withAlpha (alpha), area.getRight(), 0.0f, false);
        grad.addColour (0.4, col::magenta.withAlpha (alpha));
        grad.addColour (0.7, col::purple.withAlpha (alpha));
        return grad;
    }
}

// =======================================================================================
//  Panel
// =======================================================================================
Panel::Panel (Shared& s, const juce::String& i, const juce::String& t)
    : shared (s), proc (s.processor), index (i), title (t)
{
    setSize (kPanelWidth, kPanelHeight);
}

void Panel::paint (juce::Graphics& g)
{
    drawSectionHeader (g, juce::Rectangle<float> (22.0f, 12.0f, 400.0f, 18.0f), index, title);

    for (const auto& c : captions)
        drawPrinted (g, c.text, c.area.toFloat(), c.justification, capsFont (8.8f), col::inkFaint.darker (0.1f));

    paintPanel (g);
}

Knob& Panel::knob (int param, const juce::String& label, float x, float y, Knob::Style style)
{
    auto* k = new Knob (shared, param, style, label);
    parts.add (k);
    addAndMakeVisible (k);
    k->setDialCentre (x, y);
    return *k;
}

ValueBox& Panel::box (int param, const juce::String& label, juce::Rectangle<int> area)
{
    auto* b = new ValueBox (shared, param, label);
    parts.add (b);
    addAndMakeVisible (b);
    b->setBounds (area);
    return *b;
}

Key& Panel::key (int param, const juce::String& text, juce::Rectangle<int> area, juce::Colour lit)
{
    auto* k = new Key (shared, param, text, lit);
    parts.add (k);
    addAndMakeVisible (k);
    k->setBounds (area);
    return *k;
}

Chooser& Panel::chooser (int param, const juce::String& label, juce::Rectangle<int> area)
{
    auto* c = new Chooser (shared, param, label);
    parts.add (c);
    addAndMakeVisible (c);
    c->setBounds (area);
    return *c;
}

juce::TextButton& Panel::button (const juce::String& text, juce::Rectangle<int> area, std::function<void()> onClick)
{
    auto* b = new juce::TextButton (text);
    parts.add (b);
    addAndMakeVisible (b);
    b->setBounds (area);
    b->onClick = std::move (onClick);
    return *b;
}

void Panel::caption (const juce::String& text, juce::Rectangle<int> area, juce::Justification justification)
{
    captions.push_back ({ text, area, justification });
}

float Panel::sounding (int param) const
{
    if (shared.audioAlive)
        return info (param).fromNorm (proc.engine.telemetry.shown[(size_t) param].load (std::memory_order_relaxed));

    return proc.getReal (param);
}

const juce::StringArray& panelNames()
{
    static const juce::StringArray names { "SHIMMER", "SPECTRAL", "CLOUD", "REVERSE", "GRANULAR", "MOD", "SPACE", "TONE", "EVOLVE", "ROUTING" };
    return names;
}

namespace
{

// =======================================================================================
//  01 shimmer reverb
// =======================================================================================
class ShimmerPanel : public Panel
{
public:
    explicit ShimmerPanel (Shared& s) : Panel (s, "01", "SHIMMER REVERB")
    {
        key (vox::revOn, "ON", { 176, 9, 58, 24 });
        chooser (vox::revAlgo, "Algorithm", { 246, 9, 262, 24 });

        float x = 58.0f;

        for (const auto& i : { Item { vox::revPredelay, "Pre-Delay" }, Item { vox::revDensity, "Density" }, Item { vox::revDamping, "Damping" },
                               Item { vox::revLowXover, "Low X-Over" }, Item { vox::revLowDecay, "Low Decay" }, Item { vox::revHighDecay, "High Decay" },
                               Item { vox::revEarly, "Early" }, Item { vox::revLate, "Late" }, Item { vox::revModRate, "Mod Rate" },
                               Item { vox::revInput, "Input" }, Item { vox::revLevel, "Level" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep;
        }

        caption ("SHIMMER", { 22, 160, 90, 12 });
        caption ("LAYERS", { 22, 173, 90, 12 });
        caption ("A FOLLOWS PITCH", { 22, 192, 110, 12 });

        x = 58.0f + 2.0f * kStep;

        for (const auto& i : { Item { vox::shAFb, "A Feedback" }, Item { vox::shBPitch, "B Pitch" }, Item { vox::shBFb, "B Feedback" },
                               Item { vox::shCPitch, "C Pitch" }, Item { vox::shCFb, "C Feedback" }, Item { vox::shTone, "Tone" },
                               Item { vox::shLowCut, "Low Cut" }, Item { vox::shGrain, "Smooth" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep;
        }
    }

    void tick() override    { repaint (screen); }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "DECAY OVER FREQUENCY");

        const auto area = b.reduced (14.0f, 0.0f).withTrimmedTop (26.0f).withTrimmedBottom (46.0f);
        constexpr float lowHz = 30.0f, highHz = 20000.0f;

        g.setFont (capsFont (8.4f));

        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = area.getX() + area.getWidth() * logPlace (hz, lowHz, highHz);
            g.setColour (col::star.withAlpha (0.08f));
            g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));
            g.setColour (col::starFaint);
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "K" : juce::String ((int) hz),
                        juce::Rectangle<float> (x - 18.0f, area.getBottom() + 1.0f, 36.0f, 10.0f), juce::Justification::centred, false);
        }

        // how long each part of the spectrum rings: the three decay bands, blended as the tank blends them
        const float seconds = sounding (vox::decay);
        const bool endless = seconds >= kDecayInfinite;
        const float lowMult = sounding (vox::revLowDecay), highMult = sounding (vox::revHighDecay);
        const float lowX = sounding (vox::revLowXover), damp = sounding (vox::revDamping);

        const auto timeAt = [&] (float hz)
        {
            if (endless)
                return 60.0f;

            const float wl = 1.0f / (1.0f + (hz / lowX) * (hz / lowX));
            const float r = hz / damp;
            const float wh = r * r / (1.0f + r * r);
            return juce::jlimit (0.1f, 60.0f, seconds * (1.0f + (lowMult - 1.0f) * wl + (highMult - 1.0f) * wh));
        };

        juce::Path curve;

        for (int i = 0; i <= 80; ++i)
        {
            const float hz = lowHz * std::pow (highHz / lowHz, (float) i / 80.0f);
            const float y = area.getBottom() - area.getHeight() * logPlace (timeAt (hz), 0.1f, 60.0f);
            const float x = area.getX() + area.getWidth() * (float) i / 80.0f;

            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }

        auto fill = curve;
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (across (area, 0.20f));
        g.fillPath (fill);
        g.setGradientFill (across (area, 0.95f));
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        drawGlowText (g, endless ? juce::String ("ENDLESS") : formatValue (vox::decay, seconds),
                      b.reduced (10.0f, 6.0f).withHeight (13.0f), juce::Justification::centredRight, monoFont (11.0f), col::star);

        // the three shimmer layers: interval and how much of each comes back
        const float amount = sounding (vox::shimmer) * 0.01f;
        const float intervals[3] { sounding (vox::pitch), sounding (vox::shBPitch), sounding (vox::shCPitch) };
        const float feedbacks[3] { sounding (vox::shAFb) * 0.01f, sounding (vox::shBFb) * 0.01f, sounding (vox::shCFb) * 0.01f };
        const char* const names[3] { "A", "B", "C" };
        const float w = (b.getWidth() - 28.0f) / 3.0f;

        for (int i = 0; i < 3; ++i)
        {
            const auto slot = juce::Rectangle<float> (b.getX() + 14.0f + w * (float) i, b.getBottom() - 30.0f, w - 6.0f, 20.0f);
            const float strength = amount * feedbacks[i];
            g.setColour (col::star.withAlpha (0.07f));
            g.fillRoundedRectangle (slot, 6.0f);
            g.setGradientFill (across (slot, 0.75f));
            g.fillRoundedRectangle (slot.withWidth (juce::jmax (0.0f, slot.getWidth() * strength)), 6.0f);
            g.setFont (monoFont (10.0f));
            g.setColour (col::star.withAlpha (strength > 0.01f ? 1.0f : 0.45f));
            g.drawText (juce::String (names[i]) + "  " + formatValue (vox::pitch, intervals[i]), slot, juce::Justification::centred, false);
        }
    }

private:
    const juce::Rectangle<int> screen { 880, 42, 350, 190 };
};

// =======================================================================================
//  02 spectral shimmer
// =======================================================================================
class SpectralPanel : public Panel
{
public:
    explicit SpectralPanel (Shared& s) : Panel (s, "02", "SPECTRAL SHIMMER")
    {
        key (vox::spOn, "ON", { 196, 9, 58, 24 });
        key (vox::spFreeze, "FREEZE ALL", { 266, 9, 112, 24 }, col::ice);

        // the four bands, each key under its part of the spectrum
        constexpr float edges[] { 0.0f, 0.279f, 0.551f, 0.798f, 1.0f };
        const int params[] { vox::spFrzLow, vox::spFrzLoMid, vox::spFrzHiMid, vox::spFrzHigh };
        const char* const names[] { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };

        for (int i = 0; i < 4; ++i)
        {
            const int x0 = screen.getX() + juce::roundToInt (edges[i] * (float) screen.getWidth());
            const int x1 = screen.getX() + juce::roundToInt (edges[i + 1] * (float) screen.getWidth());
            key (params[i], names[i], { x0 + 1, screen.getBottom() + 6, x1 - x0 - 2, 23 }, col::ice);
        }

        float x = 500.0f;

        for (const auto& i : { Item { vox::spSustain, "Sustain" }, Item { vox::spSmear, "Smear" }, Item { vox::spShift, "Shift" },
                               Item { vox::spStretch, "Stretch" }, Item { vox::spScatter, "Redistribute" }, Item { vox::spHarm, "Harmonics" },
                               Item { vox::spDiffusion, "Diffusion" }, Item { vox::spBright, "Brightness" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep + 5.0f;
        }

        knob (vox::spMotion, "Motion", 500.0f, kRow2);
        knob (vox::spMotionRate, "Motion Rate", 578.0f, kRow2);
        knob (vox::spLevel, "Level", 968.0f, kRow2);
        knob (vox::spSend, "To Reverb", 1046.0f, kRow2);
    }

    void tick() override    { repaint (screen); }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "WHAT IS HELD");

        const auto area = b.reduced (2.0f, 0.0f).withTrimmedTop (22.0f);
        constexpr float edges[] { 0.0f, 0.279f, 0.551f, 0.798f, 1.0f };
        const int params[] { vox::spFrzLow, vox::spFrzLoMid, vox::spFrzHiMid, vox::spFrzHigh };
        const bool all = proc.getReal (vox::spFreeze) >= 0.5f;

        // frozen bands lie under ice
        for (int i = 0; i < 4; ++i)
        {
            const auto band = juce::Rectangle<float> (area.getX() + area.getWidth() * edges[i], area.getY(),
                                                      area.getWidth() * (edges[i + 1] - edges[i]), area.getHeight());

            if (all || proc.getReal (params[i]) >= 0.5f)
            {
                g.setGradientFill (juce::ColourGradient (col::ice.withAlpha (0.0f), 0.0f, band.getY(), col::ice.withAlpha (0.16f), 0.0f, band.getBottom(), false));
                g.fillRect (band);
            }

            if (i > 0)
            {
                g.setColour (col::star.withAlpha (0.07f));
                g.fillRect (juce::Rectangle<float> (band.getX(), area.getY(), 1.0f, area.getHeight()));
            }
        }

        juce::Path line;
        const int count = vox::dsp::SpectralShimmer::kDisplayBins;

        for (int i = 0; i < count; ++i)
        {
            const float v = shared.audioAlive ? heightOf (proc.engine.spectral.getDisplayBin (i)) : 0.0f;
            const float x = area.getX() + area.getWidth() * (float) i / (float) (count - 1);
            const float y = area.getBottom() - 4.0f - v * (area.getHeight() - 10.0f);

            if (i == 0) line.startNewSubPath (x, y);
            else        line.lineTo (x, y);
        }

        auto fill = line;
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();

        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clip;
            clip.addRoundedRectangle (b, 10.0f);
            g.reduceClipRegion (clip);
            g.setGradientFill (across (area, 0.28f));
            g.fillPath (fill);
            g.setGradientFill (across (area, 0.95f));
            g.strokePath (line, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

private:
    const juce::Rectangle<int> screen { 22, 42, 420, 152 };
};

// =======================================================================================
//  03 octave cloud
// =======================================================================================
class CloudPanel : public Panel
{
public:
    explicit CloudPanel (Shared& s) : Panel (s, "03", "OCTAVE CLOUD")
    {
        key (vox::clOn, "ON", { 176, 9, 58, 24 });

        float x = 58.0f;

        for (const auto& i : { Item { vox::clLevel, "Level" }, Item { vox::clSend, "To Reverb" }, Item { vox::clUpper, "Upper" },
                               Item { vox::clLower, "Lower" }, Item { vox::clFifth, "Fifths" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep + 3.0f;
        }

        x = 58.0f;

        for (const auto& i : { Item { vox::clDensity, "Density" }, Item { vox::clSpread, "Spread" }, Item { vox::clRandom, "Random" },
                               Item { vox::clMod, "Modulation" }, Item { vox::clModRate, "Mod Rate" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep + 3.0f;
        }

        // ---- the eight layers: one column each
        const char* const rows[kClFields] { "PITCH", "FINE", "LEVEL", "PAN", "DELAY", "FORMANT", "FILTER" };

        for (int r = 0; r < kClFields; ++r)
        {
            caption (rows[r], { kTableX, kTableY + r * kRowPitch, 62, 21 });

            for (int layer = 0; layer < kNumCloudLayers; ++layer)
                box (clParam (layer, (ClField) r), {}, { kCellX + layer * kCellPitch, kTableY + r * kRowPitch, kCellPitch - 4, 21 });
        }
    }

    void tick() override    { repaint (kCellX, 38, kNumCloudLayers * kCellPitch, 20); }

    void paintPanel (juce::Graphics& g) override
    {
        const float density = sounding (vox::clDensity);

        for (int layer = 0; layer < kNumCloudLayers; ++layer)
        {
            const auto head = juce::Rectangle<float> ((float) (kCellX + layer * kCellPitch), 40.0f, (float) (kCellPitch - 4), 16.0f);
            const bool inUse = density > (float) layer + 0.01f;
            const float activity = shared.audioAlive ? proc.engine.cloud.getLayerActivity (layer) : 0.0f;

            drawLed (g, { head.getCentreX() - 14.0f, head.getCentreY() }, 3.0f, col::spectrum ((float) layer / 7.0f), juce::jlimit (0.0f, 1.0f, activity * 2.5f));
            drawPrinted (g, juce::String (layer + 1), head.withTrimmedLeft (head.getWidth() * 0.5f - 6.0f), juce::Justification::centredLeft,
                         monoFont (11.0f), inUse ? col::ink : col::inkFaint);
        }
    }

private:
    static constexpr int kTableX = 436, kCellX = 504, kCellPitch = 91, kTableY = 60, kRowPitch = 24;
};

// =======================================================================================
//  04 reverse atmosphere
// =======================================================================================
class ReversePanel : public Panel
{
public:
    explicit ReversePanel (Shared& s) : Panel (s, "04", "REVERSE ATMOSPHERE")
    {
        key (vox::rvOn, "ON", { 216, 9, 58, 24 });
        key (vox::rvFreeze, "FREEZE", { 284, 9, 86, 24 }, col::ice);
        key (vox::rvSync, "SYNC", { 380, 9, 74, 24 });
        division = &chooser (vox::rvDiv, "Length", { 464, 9, 132, 24 });

        float x = 58.0f;

        for (const auto& i : { Item { vox::rvLevel, "Level" }, Item { vox::rvSend, "To Reverb" }, Item { vox::rvLength, "Length" },
                               Item { vox::rvDensity, "Density" }, Item { vox::rvPitch, "Pitch" }, Item { vox::rvAttack, "Attack" },
                               Item { vox::rvRelease, "Release" } })
        {
            auto& k = knob (i.param, i.label, x, kRow1);

            if (i.param == vox::rvLength)
                length = &k;

            x += kStep + 4.0f;
        }

        x = 58.0f;

        for (const auto& i : { Item { vox::rvFeedback, "Feedback" }, Item { vox::rvSmear, "Texture" }, Item { vox::rvShimmer, "Shimmer" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep + 4.0f;
        }

        tick();
    }

    void tick() override
    {
        // the length is a time when it runs free and a note value when it follows the host
        const bool synced = proc.getReal (vox::rvSync) >= 0.5f;
        division->setEnabled (synced);
        division->setAlpha (synced ? 1.0f : 0.45f);
        length->setEnabled (! synced);
        length->setAlpha (synced ? 0.45f : 1.0f);
        repaint (screen);
    }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "SWELLS  -  TIME RUNS BACKWARDS INSIDE EACH");

        const auto area = b.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (14.0f);
        const float density = juce::jlimit (1.0f, 6.0f, sounding (vox::rvDensity));
        const int streams = (int) std::ceil (density - 1.0e-4f);
        const float rel = 0.005f + 0.6f * sounding (vox::rvRelease) * 0.01f;
        const float att = 0.005f + (0.985f - rel) * sounding (vox::rvAttack) * 0.01f;
        const float phase = shared.audioAlive ? proc.engine.telemetry.reversePhase.load (std::memory_order_relaxed) : 0.0f;

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.toNearestInt());

        for (int i = 0; i < streams; ++i)
        {
            const float lane = area.getHeight() / (float) streams;
            const auto row = juce::Rectangle<float> (area.getX(), area.getY() + lane * (float) i, area.getWidth(), lane - 3.0f);
            const float gain = i == streams - 1 ? 1.0f - ((float) streams - density) : 1.0f;

            for (int copy = -1; copy <= 0; ++copy)          // the pass under way, and the one that wraps round
            {
                const float start = row.getX() + row.getWidth() * (std::fmod (1.0f - vox::dsp::ReverseAtmosphere::kOffsets[i], 1.0f) + (float) copy);
                juce::Path swell;
                swell.startNewSubPath (start, row.getBottom());

                for (int p = 0; p <= 40; ++p)
                {
                    const float ph = (float) p / 40.0f;
                    float env = juce::jmin (ph / att, (1.0f - ph) / rel);
                    env = env >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * juce::jmax (0.0f, env));
                    swell.lineTo (start + row.getWidth() * ph, row.getBottom() - env * gain * (row.getHeight() - 2.0f));
                }

                swell.lineTo (start + row.getWidth(), row.getBottom());
                swell.closeSubPath();
                g.setGradientFill (across (area, 0.30f));
                g.fillPath (swell);
                g.setGradientFill (across (area, 0.9f));
                g.strokePath (swell, juce::PathStrokeType (1.1f));
            }
        }

        const float x = area.getX() + area.getWidth() * phase;
        g.setColour (col::star.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.4f, area.getHeight()));
    }

private:
    const juce::Rectangle<int> screen { 640, 42, 590, 190 };
    Chooser* division = nullptr;
    Knob* length = nullptr;
};

// =======================================================================================
//  05 granular cloud
// =======================================================================================
class GranularPanel : public Panel
{
public:
    explicit GranularPanel (Shared& s) : Panel (s, "05", "GRANULAR CLOUD")
    {
        key (vox::grOn, "ON", { 186, 9, 58, 24 });
        key (vox::grFreeze, "FREEZE", { 254, 9, 86, 24 }, col::ice);
        chooser (vox::grMode, "Mode", { 350, 9, 190, 24 });

        float x = 58.0f;

        for (const auto& i : { Item { vox::grLevel, "Level" }, Item { vox::grSend, "To Reverb" }, Item { vox::grSize, "Size" },
                               Item { vox::grDensity, "Density" }, Item { vox::grPosition, "Position" }, Item { vox::grRandom, "Random" },
                               Item { vox::grPitch, "Pitch" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep + 4.0f;
        }

        x = 58.0f;

        for (const auto& i : { Item { vox::grSpeed, "Speed" }, Item { vox::grOverlap, "Overlap" }, Item { vox::grDirection, "Direction" },
                               Item { vox::grFeedback, "Feedback" }, Item { vox::grSpread, "Spread" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep + 4.0f;
        }
    }

    void tick() override    { repaint (screen); }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "GRAINS IN THE MEMORY");
        drawStars (g, b.reduced (4.0f), 77u, 46, 0.6f);

        const auto area = b.reduced (16.0f, 0.0f).withTrimmedTop (28.0f).withTrimmedBottom (20.0f);

        g.setFont (capsFont (8.4f));
        g.setColour (col::starFaint);
        g.drawText ("11 S AGO", juce::Rectangle<float> (area.getX(), area.getBottom() + 4.0f, 80.0f, 10.0f), juce::Justification::centredLeft, false);
        g.drawText ("NOW", juce::Rectangle<float> (area.getRight() - 60.0f, area.getBottom() + 4.0f, 60.0f, 10.0f), juce::Justification::centredRight, false);
        g.drawText ("L", juce::Rectangle<float> (area.getX() - 12.0f, area.getY(), 10.0f, 10.0f), juce::Justification::centred, false);
        g.drawText ("R", juce::Rectangle<float> (area.getX() - 12.0f, area.getBottom() - 10.0f, 10.0f, 10.0f), juce::Justification::centred, false);

        g.setColour (col::star.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (area.getX(), area.getCentreY(), area.getWidth(), 1.0f));

        // where the grains are taken from
        const float lookback = sounding (vox::grPosition) * 0.01f * 6.0f / 10.9f;
        const float markX = area.getRight() - area.getWidth() * lookback;
        g.setColour (col::purple.withAlpha (0.5f));
        g.fillRect (juce::Rectangle<float> (markX, area.getY(), 1.2f, area.getHeight()));

        if (! shared.audioAlive)
            return;

        for (int i = 0; i < vox::dsp::GranularCloud::kDots; ++i)
        {
            float position = 0.0f, pan = 0.0f, amp = 0.0f;

            if (! proc.engine.granular.getDot (i, position, pan, amp))
                continue;

            const float x = area.getRight() - area.getWidth() * position;
            const float y = area.getCentreY() + pan * area.getHeight() * 0.46f;
            const float r = 1.6f + 4.2f * amp;
            const auto tint = col::spectrum (0.5f + 0.5f * pan);
            g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.55f * amp), x, y, tint.withAlpha (0.0f), x + r * 2.6f, y, true));
            g.fillEllipse (x - r * 2.6f, y - r * 2.6f, r * 5.2f, r * 5.2f);
            g.setColour (col::star.withAlpha (0.35f + 0.65f * amp));
            g.fillEllipse (x - r * 0.5f, y - r * 0.5f, r, r);
        }

        drawGlowText (g, juce::String (proc.engine.granular.getNumActive()) + " GRAINS", b.reduced (10.0f, 6.0f).withHeight (13.0f),
                      juce::Justification::centredRight, monoFont (10.5f), col::star);
    }

private:
    const juce::Rectangle<int> screen { 640, 42, 590, 190 };
};

// =======================================================================================
//  06 modulation
// =======================================================================================
/** The shape of one LFO. A custom shape is drawn right here. */
class LfoView : public juce::Component
{
public:
    LfoView (Shared& s, int lfoIndex) : shared (s), lfo (lfoIndex)
    {
        setTooltip();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        drawScreen (g, b, 8.0f, 0.55f);

        auto& mods = shared.processor.engine.mods;
        const int shape = juce::roundToInt (shared.processor.getReal (lfoParam (lfo, lfShape)));
        const float offset = shared.processor.getReal (lfoParam (lfo, lfPhase)) / 360.0f;
        const float depth = shared.processor.getReal (lfoParam (lfo, lfDepth)) * 0.01f;
        const auto area = b.reduced (7.0f, 8.0f);
        const auto tint = col::spectrum (0.1f + 0.25f * (float) lfo);

        g.setColour (col::star.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (area.getX(), area.getCentreY(), area.getWidth(), 1.0f));

        juce::Path wave;

        for (int i = 0; i <= 96; ++i)
        {
            float p = (float) i / 96.0f + offset;
            p -= std::floor (p);
            const float v = mods.preview (lfo, shape, juce::jmin (p, 0.9999f)) * depth;
            const float x = area.getX() + area.getWidth() * (float) i / 96.0f;
            const float y = area.getCentreY() - v * area.getHeight() * 0.5f;

            if (i == 0) wave.startNewSubPath (x, y);
            else        wave.lineTo (x, y);
        }

        g.setColour (tint.withAlpha (0.25f));
        g.strokePath (wave, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (tint);
        g.strokePath (wave, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // what it is doing right now
        const float now = shared.audioAlive ? mods.shownValue (lfo) : 0.0f;
        const float y = area.getCentreY() - now * area.getHeight() * 0.5f;
        g.setColour (col::star);
        g.fillEllipse (area.getRight() - 3.0f, y - 2.5f, 5.0f, 5.0f);

        g.setFont (capsFont (8.4f));
        g.setColour (col::starDim);
        g.drawText ("LFO " + juce::String (lfo + 1) + (shape == vox::dsp::ModSources::custom ? "  -  DRAW" : ""),
                    b.reduced (7.0f, 4.0f).withHeight (10.0f), juce::Justification::centredLeft, false);
    }

    void mouseDown (const juce::MouseEvent& e) override     { last = -1; draw (e); }
    void mouseDrag (const juce::MouseEvent& e) override     { draw (e); }

private:
    void setTooltip() {}

    void draw (const juce::MouseEvent& e)
    {
        auto& proc = shared.processor;

        if (juce::roundToInt (proc.getReal (lfoParam (lfo, lfShape))) != vox::dsp::ModSources::custom)
            return;

        const auto area = getLocalBounds().toFloat().reduced (8.0f, 9.0f);
        const int points = vox::dsp::ModSources::kCurvePoints;
        const int at = juce::jlimit (0, points - 1, (int) ((e.position.x - area.getX()) / area.getWidth() * (float) points));
        const float v = juce::jlimit (-1.0f, 1.0f, (area.getCentreY() - e.position.y) / (area.getHeight() * 0.5f));

        // (fill in what a fast stroke skips)
        const int from = last < 0 ? at : last;

        for (int i = juce::jmin (from, at); i <= juce::jmax (from, at); ++i)
            proc.engine.mods.setCurvePoint (lfo, i, v);

        last = at;

        if (shared.stateEdited != nullptr)
            shared.stateEdited();

        repaint();
    }

    Shared& shared;
    const int lfo;
    int last = -1;
};

/** A modulation source in the matrix: shows what it is doing, and can be dragged onto a
    destination - a column of the matrix, or one of the dials it can move. */
class SourceChip : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    SourceChip (Shared& s, int sourceIndex) : shared (s), source (sourceIndex)
    {
        setTooltip (modSourceNames()[source] + ". Drag it onto a column, or onto a dial it can move, to assign it.");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const auto tint = col::spectrum (0.08f + 0.18f * (float) source);

        g.setColour (col::dark);
        g.fillRoundedRectangle (b, 7.0f);

        const float v = shared.audioAlive ? shared.processor.engine.mods.shownValue (source) : 0.0f;
        const float mid = source == srcEnv ? b.getX() + 3.0f : b.getCentreX();
        const float reach = (source == srcEnv ? b.getWidth() - 6.0f : b.getWidth() * 0.5f - 3.0f) * juce::jlimit (-1.0f, 1.0f, v);
        g.setColour (tint.withAlpha (0.8f));
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (mid, mid + reach), b.getBottom() - 4.5f, std::abs (reach), 2.5f), 1.2f);

        static const char* const names[] { "LFO 1", "LFO 2", "LFO 3", "LFO 4", "ENV", "RND" };
        g.setFont (capsFont (8.6f));
        g.setColour (col::star);
        g.drawText (names[source], b.withTrimmedBottom (3.0f), juce::Justification::centred, false);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 4)
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
                if (! container->isDragAndDropActive())
                    container->startDragging ("modsrc:" + juce::String (source), this);
    }

private:
    Shared& shared;
    const int source;
};

/** The head of a matrix column: a place to drop a source. */
class DestHead : public juce::Component,
                 public juce::DragAndDropTarget,
                 public juce::SettableTooltipClient
{
public:
    DestHead (Shared& s, int destIndex) : shared (s), dest (destIndex)
    {
        setTooltip (modDestNames()[dest] + ". Drop a source here, or drag in the cells below.");
    }

    void paint (juce::Graphics& g) override
    {
        static const char* const names[] { "PITCH", "SIZE", "DECAY", "DIFF", "SPEC", "GSIZE", "GPOS", "WIDTH", "PAN", "CUT", "FDBK", "SHIM", "MOD" };
        const auto b = getLocalBounds().toFloat();

        if (over)
        {
            g.setColour (col::violet.withAlpha (0.18f));
            g.fillRoundedRectangle (b, 5.0f);
        }

        drawPrinted (g, names[dest], b, juce::Justification::centred, capsFont (7.6f), over ? col::violet : col::inkDim);
    }

    bool isInterestedInDragSource (const SourceDetails& d) override    { return d.description.toString().startsWith ("modsrc:"); }
    void itemDragEnter (const SourceDetails&) override                  { over = true; repaint(); }
    void itemDragExit (const SourceDetails&) override                   { over = false; repaint(); }

    void itemDropped (const SourceDetails& d) override
    {
        over = false;
        const int source = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();

        if (source >= 0 && source < kNumModSources)
        {
            auto& proc = shared.processor;
            const int cell = matrixParam (source, dest);
            proc.undoManager.beginNewTransaction ("Assign modulation");

            if (std::abs (proc.getReal (cell)) < 0.5f)
                proc.setReal (cell, dest == dstPitch ? 2.0f : 35.0f);
        }

        repaint();
    }

private:
    Shared& shared;
    const int dest;
    bool over = false;
};

class ModPanel : public Panel
{
public:
    explicit ModPanel (Shared& s) : Panel (s, "06", "MODULATION")
    {
        caption ("DRAG A SOURCE ONTO A COLUMN OR A DIAL  -  DRAG IN A CELL TO SET HOW MUCH", { 672, 14, 560, 14 }, juce::Justification::centredRight);

        for (int i = 0; i < kNumLfos; ++i)
        {
            const int x = 22 + i * 126;
            auto* view = new LfoView (s, i);
            extras.add (view);
            addAndMakeVisible (view);
            view->setBounds (x, 40, 120, 50);
            lfoViews[i] = view;

            chooser (lfoParam (i, lfShape), {}, { x, 94, 120, 22 });
            key (lfoParam (i, lfSync), "SYNC", { x, 119, 50, 22 });
            rates[i] = &box (lfoParam (i, lfRate), {}, { x + 53, 119, 67, 22 });
            divisions[i] = &chooser (lfoParam (i, lfDiv), {}, { x + 53, 119, 67, 22 });
            box (lfoParam (i, lfPhase), "Phase", { x, 144, 120, 21 });
            box (lfoParam (i, lfDepth), "Depth", { x, 168, 120, 21 });
            box (lfoParam (i, lfSmooth), "Smooth", { x, 192, 120, 21 });
        }

        caption ("ENVELOPE", { 536, 40, 118, 12 });
        box (vox::envAttack, "Attack", { 536, 55, 118, 21 });
        box (vox::envRelease, "Release", { 536, 79, 118, 21 });
        box (vox::envSens, "Sens", { 536, 103, 118, 21 });
        chooser (vox::envSource, {}, { 536, 127, 118, 22 });

        caption ("RANDOM", { 536, 158, 118, 12 });
        box (vox::rndRate, "Rate", { 536, 173, 118, 21 });
        box (vox::rndSmooth, "Smooth", { 536, 197, 118, 21 });

        // ---- the matrix
        for (int d = 0; d < kNumModDests; ++d)
        {
            auto* head = new DestHead (s, d);
            extras.add (head);
            addAndMakeVisible (head);
            head->setBounds (kCellX + d * kCellPitch, 40, kCellPitch - 2, 18);
        }

        for (int src = 0; src < kNumModSources; ++src)
        {
            const int y = 62 + src * 26;
            auto* chip = new SourceChip (s, src);
            extras.add (chip);
            addAndMakeVisible (chip);
            chip->setBounds (672, y, 52, 22);
            chips[src] = chip;

            for (int d = 0; d < kNumModDests; ++d)
                box (matrixParam (src, d), {}, { kCellX + d * kCellPitch, y, kCellPitch - 2, 22 }).setCompact (true);
        }

        tick();
    }

    void tick() override
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            const bool synced = proc.getReal (lfoParam (i, lfSync)) >= 0.5f;
            rates[i]->setVisible (! synced);
            divisions[i]->setVisible (synced);
            lfoViews[i]->repaint();
        }

        for (auto* c : chips)
            c->repaint();
    }

private:
    static constexpr int kCellX = 728, kCellPitch = 39;

    juce::OwnedArray<juce::Component> extras;
    LfoView* lfoViews[kNumLfos] {};
    ValueBox* rates[kNumLfos] {};
    Chooser* divisions[kNumLfos] {};
    SourceChip* chips[kNumModSources] {};
};

// =======================================================================================
//  07 stereo space
// =======================================================================================
class SpacePanel : public Panel
{
public:
    explicit SpacePanel (Shared& s) : Panel (s, "07", "STEREO SPACE")
    {
        key (vox::stOn, "ON", { 176, 9, 58, 24 });
        caption ("WIDTH IS ONE OF THE MAIN DIALS", { 246, 14, 300, 14 });

        float x = 58.0f;

        for (const auto& i : { Item { vox::stMid, "Mid" }, Item { vox::stSide, "Side" }, Item { vox::stLowWidth, "Low Width" },
                               Item { vox::stXover, "Crossover" }, Item { vox::stDiffusion, "Diffusion" }, Item { vox::stAsym, "Asymmetry" },
                               Item { vox::stDepth, "Depth" }, Item { vox::stPos, "Position" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep + 4.0f;
        }

        x = 58.0f;

        for (const auto& i : { Item { vox::stPanRate, "Pan Rate" }, Item { vox::stPanDepth, "Pan Depth" }, Item { vox::stRotRate, "Rotation Rate" },
                               Item { vox::stRotDepth, "Rotation" }, Item { vox::stModL, "Left Mod" }, Item { vox::stModR, "Right Mod" },
                               Item { vox::stModRate, "Mod Rate" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep + 4.0f;
        }
    }

    void tick() override    { repaint (screen); }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "BETWEEN THE SPEAKERS");

        const float radius = b.getHeight() * 0.5f - 22.0f;
        const juce::Point<float> c (b.getX() + radius + 30.0f, b.getCentreY() + 8.0f);

        g.setColour (col::star.withAlpha (0.10f));
        g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 1.0f);
        g.setColour (col::star.withAlpha (0.07f));
        g.drawLine (c.x - radius * 0.7071f, c.y - radius * 0.7071f, c.x + radius * 0.7071f, c.y + radius * 0.7071f, 1.0f);
        g.drawLine (c.x + radius * 0.7071f, c.y - radius * 0.7071f, c.x - radius * 0.7071f, c.y + radius * 0.7071f, 1.0f);

        const auto& tel = proc.engine.telemetry;

        if (shared.audioAlive)
        {
            const int mask = Telemetry::kScope - 1;
            const int pos = tel.scopePos.load (std::memory_order_relaxed);
            juce::Point<float> points[256];
            float peak = 0.02f;

            for (int i = 0; i < 256; ++i)
            {
                const auto at = (size_t) ((pos - i * 3) & mask);
                const float l = tel.outLeft[at].load (std::memory_order_relaxed), r = tel.outRight[at].load (std::memory_order_relaxed);
                points[i] = { (l - r) * 0.7071f, (l + r) * 0.7071f };
                peak = juce::jmax (peak, std::abs (points[i].x), std::abs (points[i].y));
            }

            const float gain = radius * 0.9f / juce::jmax (0.05f, peak);

            for (int i = 0; i < 256; ++i)
            {
                const float x = c.x + juce::jlimit (-radius, radius, points[i].x * gain);
                const float y = c.y - juce::jlimit (-radius, radius, points[i].y * gain);
                g.setColour (col::spectrum (0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, points[i].x * gain / radius)).withAlpha (0.12f + 0.5f * (1.0f - (float) i / 256.0f)));
                g.fillEllipse (x - 1.0f, y - 1.0f, 2.0f, 2.0f);
            }
        }

        // ---- the widths below and above the crossover, and the correlation
        const float left = c.x + radius + 34.0f;
        const auto bars = juce::Rectangle<float> (left, b.getY() + 38.0f, b.getRight() - left - 18.0f, b.getHeight() - 60.0f);
        const float correlation = shared.audioAlive ? tel.correlation.load (std::memory_order_relaxed) : 1.0f;

        const auto row = [&] (int n, const juce::String& name, float amount, const juce::String& value)
        {
            const auto r = juce::Rectangle<float> (bars.getX(), bars.getY() + 44.0f * (float) n, bars.getWidth(), 12.0f);
            g.setFont (capsFont (8.6f));
            g.setColour (col::starFaint);
            g.drawText (name, r, juce::Justification::centredLeft, false);
            g.setFont (monoFont (10.0f));
            g.setColour (col::star);
            g.drawText (value, r, juce::Justification::centredRight, false);

            const auto slot = juce::Rectangle<float> (r.getX(), r.getBottom() + 5.0f, r.getWidth(), 6.0f);
            g.setColour (col::star.withAlpha (0.10f));
            g.fillRoundedRectangle (slot, 3.0f);
            g.setGradientFill (across (slot, 0.9f));
            g.fillRoundedRectangle (slot.withWidth (slot.getWidth() * juce::jlimit (0.0f, 1.0f, amount)), 3.0f);
        };

        row (0, "WIDTH ABOVE THE CROSSOVER", sounding (vox::width) / 200.0f, formatValue (vox::width, sounding (vox::width)));
        row (1, "WIDTH BELOW IT", sounding (vox::stLowWidth) / 200.0f, formatValue (vox::stLowWidth, sounding (vox::stLowWidth)));
        row (2, "MONO COMPATIBILITY", (correlation + 1.0f) * 0.5f, juce::String (correlation, 2));
    }

private:
    const juce::Rectangle<int> screen { 716, 42, 514, 190 };
};

// =======================================================================================
//  08 tone and texture
// =======================================================================================
/** The response of the wet path's filters and EQ. The four points are the EQ bands:
    drag one for frequency and gain, turn the wheel over it for its width. */
class EqView : public juce::Component,
               public juce::SettableTooltipClient
{
public:
    explicit EqView (Shared& s) : shared (s), proc (s.processor)
    {
        setTooltip ("The tone of the wet signal. Drag a point for frequency and gain, turn the wheel over it for width.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "WET TONE");

        const auto area = plot();
        g.setFont (capsFont (8.2f));

        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = area.getX() + area.getWidth() * logPlace (hz, kLow, kHigh);
            g.setColour (col::star.withAlpha (0.08f));
            g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));
        }

        for (float db : { -12.0f, 0.0f, 12.0f })
        {
            const float y = yOf (db);
            g.setColour (col::star.withAlpha (db == 0.0f ? 0.14f : 0.06f));
            g.fillRect (juce::Rectangle<float> (area.getX(), y, area.getWidth(), 1.0f));
        }

        // ---- the curve
        vox::dsp::Biquad bands[kNumEqBands];
        const float fs = 48000.0f;

        for (int i = 0; i < kNumEqBands; ++i)
        {
            const float f = value (eqParam (i, eqfFreq)), gain = value (eqParam (i, eqfGain)), q = value (eqParam (i, eqfQ));

            if (i == 0)                         bands[i].setLowShelf (f, q, gain, fs);
            else if (i == kNumEqBands - 1)      bands[i].setHighShelf (f, q, gain, fs);
            else                                bands[i].setPeak (f, q, gain, fs);
        }

        const float hp = value (vox::tnHP), lp = value (vox::tnLP);
        const float q = 0.7071f * std::pow (12.0f, value (vox::tnRes) * 0.01f);

        juce::Path curve;

        for (int i = 0; i <= 120; ++i)
        {
            const float hz = kLow * std::pow (kHigh / kLow, (float) i / 120.0f);
            float m = 1.0f;

            for (auto& band : bands)
                m *= band.magnitudeAt (hz, fs);

            if (hp > 21.0f)
            {
                const float r = hz / hp;
                m *= r * r / std::sqrt ((1.0f - r * r) * (1.0f - r * r) + (r / q) * (r / q));
            }

            if (lp < 19900.0f)
            {
                const float r = hz / lp;
                m *= 1.0f / std::sqrt ((1.0f - r * r) * (1.0f - r * r) + (r / q) * (r / q));
            }

            const float y = juce::jlimit (area.getY() - 4.0f, area.getBottom() + 4.0f, yOf (juce::Decibels::gainToDecibels (m, -60.0f)));
            const float x = area.getX() + area.getWidth() * (float) i / 120.0f;

            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }

        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (b.toNearestInt());

            auto fill = curve;
            fill.lineTo (area.getRight(), yOf (0.0f));
            fill.lineTo (area.getX(), yOf (0.0f));
            fill.closeSubPath();
            g.setGradientFill (across (area, 0.18f));
            g.fillPath (fill);
            g.setGradientFill (across (area, 0.95f));
            g.strokePath (curve, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // ---- the four bands
        for (int i = 0; i < kNumEqBands; ++i)
        {
            const auto p = node (i);
            const auto tint = col::spectrum (0.1f + 0.27f * (float) i);
            const bool hot = i == grabbed || i == hover;

            g.setGradientFill (juce::ColourGradient (tint.withAlpha (hot ? 0.6f : 0.35f), p.x, p.y, tint.withAlpha (0.0f), p.x + 13.0f, p.y, true));
            g.fillEllipse (p.x - 13.0f, p.y - 13.0f, 26.0f, 26.0f);
            g.setColour (col::space);
            g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
            g.setColour (tint);
            g.drawEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f, 1.5f);
            g.setFont (monoFont (8.6f));
            g.setColour (col::star);
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f), juce::Justification::centred, false);
        }

        if (grabbed >= 0 || hover >= 0)
        {
            const int i = grabbed >= 0 ? grabbed : hover;
            drawGlowText (g, formatValue (eqParam (i, eqfFreq), proc.getReal (eqParam (i, eqfFreq))) + "   "
                               + formatValue (eqParam (i, eqfGain), proc.getReal (eqParam (i, eqfGain))) + "   Q "
                               + juce::String (proc.getReal (eqParam (i, eqfQ)), 2),
                          b.reduced (10.0f, 6.0f).withHeight (12.0f), juce::Justification::centredRight, monoFont (10.0f), col::star);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int over = nodeAt (e.position);

        if (over != hover)
        {
            hover = over;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override       { hover = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabbed = nodeAt (e.position);

        if (grabbed < 0)
            return;

        proc.undoManager.beginNewTransaction ("EQ");
        proc.param (eqParam (grabbed, eqfFreq))->beginChangeGesture();
        proc.param (eqParam (grabbed, eqfGain))->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (grabbed < 0)
            return;

        const auto area = plot();
        const float hz = kLow * std::pow (kHigh / kLow, juce::jlimit (0.0f, 1.0f, (e.position.x - area.getX()) / area.getWidth()));
        const float db = juce::jlimit (-18.0f, 18.0f, (area.getCentreY() - e.position.y) / (area.getHeight() * 0.5f) * kRange);
        proc.setReal (eqParam (grabbed, eqfFreq), hz);
        proc.setReal (eqParam (grabbed, eqfGain), db);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (grabbed >= 0)
        {
            proc.param (eqParam (grabbed, eqfFreq))->endChangeGesture();
            proc.param (eqParam (grabbed, eqfGain))->endChangeGesture();
        }

        grabbed = -1;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = nodeAt (e.position);

        if (i >= 0)
            proc.setReal (eqParam (i, eqfGain), 0.0f);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int i = nodeAt (e.position);

        if (i >= 0)
            proc.setReal (eqParam (i, eqfQ), proc.getReal (eqParam (i, eqfQ)) * std::pow (2.0f, wheel.deltaY * 1.5f));
    }

private:
    static constexpr float kLow = 30.0f, kHigh = 20000.0f, kRange = 20.0f;

    juce::Rectangle<float> plot() const     { return getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (8.0f); }
    float yOf (float db) const              { const auto a = plot(); return a.getCentreY() - db / kRange * a.getHeight() * 0.5f; }

    float value (int param) const
    {
        if (shared.audioAlive)
            return info (param).fromNorm (proc.engine.telemetry.shown[(size_t) param].load (std::memory_order_relaxed));

        return proc.getReal (param);
    }

    juce::Point<float> node (int band) const
    {
        const auto a = plot();
        return { a.getX() + a.getWidth() * logPlace (proc.getReal (eqParam (band, eqfFreq)), kLow, kHigh),
                 juce::jlimit (a.getY() + 4.0f, a.getBottom() - 4.0f, yOf (proc.getReal (eqParam (band, eqfGain)))) };
    }

    int nodeAt (juce::Point<float> p) const
    {
        int best = -1;
        float nearest = 14.0f;

        for (int i = 0; i < kNumEqBands; ++i)
            if (const float d = node (i).getDistanceFrom (p); d < nearest)
            {
                nearest = d;
                best = i;
            }

        return best;
    }

    Shared& shared;
    VoxShimmerProcessor& proc;
    int grabbed = -1, hover = -1;
};

class TonePanel : public Panel
{
public:
    explicit TonePanel (Shared& s) : Panel (s, "08", "TONE & TEXTURE"), eq (s)
    {
        key (vox::tnOn, "ON", { 186, 9, 58, 24 });
        chooser (vox::tonePos, "Wet tone", { 254, 9, 150, 24 });
        chooser (vox::tnSatType, "Saturation", { 414, 9, 190, 24 });

        addAndMakeVisible (eq);
        eq.setBounds (22, 42, 400, 190);

        float x = 470.0f;

        for (const auto& i : { Item { vox::tnHP, "High-Pass" }, Item { vox::tnLP, "Low-Pass" }, Item { vox::tnRes, "Resonance" },
                               Item { vox::tnDrive, "Saturation" }, Item { vox::tnTape, "Tape" }, Item { vox::tnExciter, "Enhance" },
                               Item { vox::tnBits, "Bit Depth" }, Item { vox::tnRate, "Rate Reduce" }, Item { vox::tnNoise, "Noise" } })
        {
            knob (i.param, i.label, x, kRow1);
            x += kStep + 12.0f;
        }

        caption ("THE DRY VOICE", { 432, 160, 100, 12 });
        caption ("HAS ITS OWN", { 432, 173, 100, 12 });
        x = 470.0f + kStep + 12.0f;

        for (const auto& i : { Item { vox::dryHP, "Dry High-Pass" }, Item { vox::dryLP, "Dry Low-Pass" }, Item { vox::dryDrive, "Dry Warmth" },
                               Item { vox::dryAir, "Dry Air" } })
        {
            knob (i.param, i.label, x, kRow2);
            x += kStep + 12.0f;
        }

        caption ("EQ WIDTH", { 1000, 150, 110, 12 });

        for (int i = 0; i < kNumEqBands; ++i)
            box (eqParam (i, eqfQ), "Q " + juce::String (i + 1), { 1000 + (i % 2) * 116, 166 + (i / 2) * 26, 110, 22 });
    }

    void tick() override    { eq.repaint(); }

private:
    EqView eq;
};

// =======================================================================================
//  evolve
// =======================================================================================
/** The EVOLVE curve: drag across it to draw. The line that travels over it is where the
    cycle is right now. */
class EvolveView : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    explicit EvolveView (Shared& s) : shared (s)
    {
        setTooltip ("The shape everything on the right follows over one cycle. Drag across it to draw your own.");
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "ONE CYCLE  -  DRAW HERE");
        drawStars (g, b.reduced (4.0f), 311u, 50, 0.5f);

        const auto area = plot();
        auto& engine = shared.processor.engine;
        const int points = EvolveCurve::kPoints;

        for (int i = 1; i < 4; ++i)
        {
            g.setColour (col::star.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (area.getX() + area.getWidth() * (float) i / 4.0f, area.getY(), 1.0f, area.getHeight()));
        }

        juce::Path curve;

        for (int i = 0; i < points; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / (float) (points - 1);
            const float y = area.getBottom() - engine.evolve.get (i) * area.getHeight();

            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }

        auto fill = curve;
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (across (area, 0.22f));
        g.fillPath (fill);
        g.setGradientFill (across (area, 0.95f));
        g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (shared.audioAlive && shared.processor.getReal (vox::evOn) >= 0.5f)
        {
            const float phase = engine.telemetry.evolvePhase.load (std::memory_order_relaxed);
            const float x = area.getX() + area.getWidth() * phase;
            const float y = area.getBottom() - engine.evolve.at (phase) * area.getHeight();
            g.setColour (col::star.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.2f, area.getHeight()));
            g.setGradientFill (juce::ColourGradient (col::star.withAlpha (0.7f), x, y, col::star.withAlpha (0.0f), x + 10.0f, y, true));
            g.fillEllipse (x - 10.0f, y - 10.0f, 20.0f, 20.0f);
            g.setColour (col::star);
            g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override     { last = -1; draw (e); }
    void mouseDrag (const juce::MouseEvent& e) override     { draw (e); }

private:
    juce::Rectangle<float> plot() const     { return getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (10.0f); }

    void draw (const juce::MouseEvent& e)
    {
        const auto area = plot();
        const int points = EvolveCurve::kPoints;
        const int at = juce::jlimit (0, points - 1, juce::roundToInt ((e.position.x - area.getX()) / area.getWidth() * (float) (points - 1)));
        const float v = juce::jlimit (0.0f, 1.0f, (area.getBottom() - e.position.y) / area.getHeight());
        auto& curve = shared.processor.engine.evolve;

        if (last < 0 || last == at)
        {
            curve.set (at, v);
        }
        else
        {
            // (a fast stroke skips points: join them with a straight line)
            const float from = curve.get (last);

            for (int i = juce::jmin (last, at); i <= juce::jmax (last, at); ++i)
                curve.set (i, juce::jmap ((float) std::abs (i - last) / (float) std::abs (at - last), from, v));
        }

        last = at;

        if (shared.stateEdited != nullptr)
            shared.stateEdited();

        repaint();
    }

    Shared& shared;
    int last = -1;
};

class EvolvePanel : public Panel
{
public:
    explicit EvolvePanel (Shared& s) : Panel (s, "09", "EVOLVE"), view (s)
    {
        key (vox::evOn, "ON", { 126, 9, 58, 24 });
        key (vox::evSync, "SYNC", { 194, 9, 74, 24 });
        bars = &chooser (vox::evBars, "Length", { 278, 9, 150, 24 });
        seconds = &box (vox::evTime, "Length", { 278, 10, 150, 22 });
        chooser (vox::evMode, "Mode", { 438, 9, 150, 24 });
        box (vox::evDepth, "Depth", { 598, 10, 130, 22 });

        button ("RESTART", { 738, 9, 84, 24 }, [this] { proc.engine.evolveRestart.store (true); });

        addAndMakeVisible (view);
        view.setBounds (22, 42, 700, 190);

        // ---- ready-made shapes
        static const char* const shapes[] { "rise", "fall", "arc", "valley", "wave", "steps", "swell", "late" };
        caption ("SHAPES", { 736, 44, 100, 12 });

        for (int i = 0; i < 8; ++i)
        {
            const juce::String name (shapes[i]);

            button (name.toUpperCase(), { 736 + (i % 2) * 74, 60 + (i / 2) * 28, 70, 24 }, [this, name]
            {
                float points[EvolveCurve::kPoints];
                fillEvolveShape (name.toRawUTF8(), points, EvolveCurve::kPoints);

                for (int p = 0; p < EvolveCurve::kPoints; ++p)
                    proc.engine.evolve.set (p, points[p]);

                if (shared.stateEdited != nullptr)
                    shared.stateEdited();

                view.repaint();
            });
        }

        // ---- what follows the curve, and how far
        caption ("WHAT FOLLOWS THE CURVE", { 900, 44, 330, 12 });
        const Item targets[] { { vox::evReverb, "Reverb" }, { vox::evShimmer, "Shimmer" }, { vox::evPitch, "Pitch" }, { vox::evWidth, "Width" },
                               { vox::evBright, "Brightness" }, { vox::evGrain, "Grain Density" }, { vox::evBloom, "Bloom" }, { vox::evMix, "Mix" } };

        for (int i = 0; i < 8; ++i)
            box (targets[i].param, targets[i].label, { 900 + (i % 2) * 168, 62 + (i / 2) * 28, 162, 23 });

        caption ("DRAG RIGHT: IT RISES WITH THE CURVE", { 900, 182, 330, 12 });
        caption ("DRAG LEFT: IT FALLS AS THE CURVE RISES", { 900, 197, 330, 12 });
        tick();
    }

    void tick() override
    {
        const bool synced = proc.getReal (vox::evSync) >= 0.5f;
        bars->setVisible (synced);
        seconds->setVisible (! synced);
        view.repaint();
    }

private:
    EvolveView view;
    Chooser* bars = nullptr;
    ValueBox* seconds = nullptr;
};

// =======================================================================================
//  routing and setup
// =======================================================================================
class RoutingPanel : public Panel
{
public:
    explicit RoutingPanel (Shared& s) : Panel (s, "10", "ROUTING & SETUP")
    {
        chooser (vox::routing, "Routing", { 22, 42, 250, 24 });
        chooser (vox::order, "Order", { 22, 72, 250, 24 });
        key (vox::wetOnly, "WET ONLY", { 22, 104, 120, 24 });
        chooser (vox::oversampling, "Quality", { 152, 104, 120, 24 });

        caption ("DUCKING  -  ROOM FOR THE VOICE", { 22, 140, 250, 12 });
        box (vox::duck, "Amount", { 22, 156, 250, 22 });
        box (vox::duckRelease, "Release", { 22, 182, 250, 22 });
        chooser (vox::duckSource, "Listens to", { 22, 208, 250, 24 });

        caption ("FROZEN UNIVERSE  -  WHAT THE FREEZE KEY HOLDS", { 866, 44, 364, 12 });
        chooser (vox::fzMode, "Mode", { 866, 60, 180, 24 });

        float x = 902.0f;

        for (const auto& i : { Item { vox::fzSustain, "Sustain" }, Item { vox::fzRelease, "Release" }, Item { vox::fzPitch, "Pitch" },
                               Item { vox::fzMotion, "Motion" }, Item { vox::fzLevel, "Level" } })
        {
            knob (i.param, i.label, x, 150.0f, Knob::Style::small);
            x += 72.0f;
        }
    }

    void tick() override    { repaint (screen); }

    void paintPanel (juce::Graphics& g) override
    {
        const auto b = screen.toFloat();
        drawScreen (g, b, 10.0f, 0.7f);
        screenTitle (g, b, "SIGNAL PATH");

        const int mode = juce::roundToInt (proc.getReal (vox::routing));
        const auto order = generatorOrder (juce::roundToInt (proc.getReal (vox::order)));
        const int onParams[] { vox::clOn, vox::grOn, vox::rvOn, vox::spOn };
        static const char* const names[] { "CLOUD", "GRAINS", "REVERSE", "SPECTRAL" };
        const auto& tel = proc.engine.telemetry;

        const auto node = [&] (juce::Rectangle<float> r, const juce::String& text, bool lit, juce::Colour tint)
        {
            g.setColour (lit ? tint.withAlpha (0.22f) : col::star.withAlpha (0.05f));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (lit ? tint : col::star.withAlpha (0.22f));
            g.drawRoundedRectangle (r, 7.0f, 1.2f);
            g.setFont (capsFont (8.4f));
            g.setColour (lit ? col::star : col::starFaint);
            g.drawText (text, r, juce::Justification::centred, false);
        };

        const auto wire = [&] (juce::Point<float> from, juce::Point<float> to, bool lit)
        {
            juce::Path p;
            p.startNewSubPath (from);
            const float mid = (from.x + to.x) * 0.5f;
            p.cubicTo (mid, from.y, mid, to.y, to.x, to.y);
            g.setColour (lit ? col::purple.withAlpha (0.75f) : col::star.withAlpha (0.14f));
            g.strokePath (p, juce::PathStrokeType (1.3f));
        };

        const auto area = b.reduced (14.0f, 0.0f).withTrimmedTop (26.0f).withTrimmedBottom (12.0f);
        const float boxW = 78.0f, boxH = 24.0f;
        const float lane = area.getHeight() / 4.0f;
        const bool reverbOn = proc.getReal (vox::revOn) >= 0.5f;

        const auto voice  = juce::Rectangle<float> (area.getX(), area.getCentreY() - boxH * 0.5f, 62.0f, boxH);
        const auto out    = juce::Rectangle<float> (area.getRight() - 56.0f, area.getCentreY() - boxH * 0.5f, 56.0f, boxH);
        const auto tone   = out.translated (-(boxW + 4.0f), 0.0f).withWidth (boxW - 10.0f);
        const auto space  = tone.translated (-(boxW + 0.0f), 0.0f);
        const float genX  = mode == 2 ? space.getX() - boxW - 26.0f : voice.getRight() + 34.0f;
        const float revX  = mode == 2 ? voice.getRight() + 34.0f : space.getX() - boxW - 26.0f;
        const auto reverb = juce::Rectangle<float> (revX, area.getCentreY() - boxH * 0.5f, boxW, boxH);

        node (voice, "VOICE", true, col::pink);
        node (reverb, "REVERB", reverbOn, col::purple);
        node (space, "SPACE", proc.getReal (vox::stOn) >= 0.5f, col::spectrum (0.75f));
        node (tone, "TONE", proc.getReal (vox::tnOn) >= 0.5f, col::spectrum (0.85f));
        node (out, "OUT", true, col::ice);

        wire ({ space.getRight(), space.getCentreY() }, { tone.getX(), tone.getCentreY() }, true);
        wire ({ tone.getRight(), tone.getCentreY() }, { out.getX(), out.getCentreY() }, true);

        juce::Rectangle<float> previous;

        for (int k = 0; k < kNumGenerators; ++k)
        {
            const int gen = order[(size_t) k];
            const auto r = juce::Rectangle<float> (genX, area.getY() + lane * (float) k + (lane - boxH) * 0.5f, boxW, boxH);
            const bool lit = proc.getReal (onParams[gen]) >= 0.5f || (shared.audioAlive && tel.genLevel[gen].load (std::memory_order_relaxed) > 0.001f);
            node (r, names[gen], lit, col::spectrum (0.15f + 0.2f * (float) gen));

            if (mode == 2)
            {
                wire ({ reverb.getRight(), reverb.getCentreY() }, { r.getX(), r.getCentreY() }, lit && reverbOn);
                wire ({ r.getRight(), r.getCentreY() }, { space.getX(), space.getCentreY() }, lit);
            }
            else
            {
                wire ({ voice.getRight(), voice.getCentreY() }, { r.getX(), r.getCentreY() }, lit);
                wire ({ r.getRight(), r.getCentreY() }, { reverb.getX(), reverb.getCentreY() }, lit && reverbOn);

                if (mode == 1 && k > 0)         // cascade: each one also hears the ones above it
                {
                    g.setColour (col::magenta.withAlpha (0.7f));
                    g.drawArrow (juce::Line<float> (previous.getCentreX(), previous.getBottom() + 1.0f, r.getCentreX(), r.getY() - 1.0f), 1.2f, 6.0f, 5.0f);
                }
            }

            previous = r;
        }

        if (mode == 2)
            wire ({ voice.getRight(), voice.getCentreY() }, { reverb.getX(), reverb.getCentreY() }, reverbOn);

        wire ({ reverb.getRight(), reverb.getCentreY() }, { space.getX(), space.getCentreY() }, reverbOn && mode != 2);

        if (mode == 2)
        {
            juce::Path direct;
            direct.startNewSubPath (reverb.getCentreX(), reverb.getBottom());
            direct.cubicTo (reverb.getCentreX(), area.getBottom() + 2.0f, space.getCentreX(), area.getBottom() + 2.0f, space.getCentreX(), space.getBottom());
            g.setColour (reverbOn ? col::purple.withAlpha (0.6f) : col::star.withAlpha (0.14f));
            g.strokePath (direct, juce::PathStrokeType (1.3f));
        }
    }

private:
    const juce::Rectangle<int> screen { 290, 42, 556, 190 };
};

} // namespace

std::unique_ptr<Panel> makePanel (int index, Shared& shared)
{
    switch (index)
    {
        case 0:     return std::make_unique<ShimmerPanel> (shared);
        case 1:     return std::make_unique<SpectralPanel> (shared);
        case 2:     return std::make_unique<CloudPanel> (shared);
        case 3:     return std::make_unique<ReversePanel> (shared);
        case 4:     return std::make_unique<GranularPanel> (shared);
        case 5:     return std::make_unique<ModPanel> (shared);
        case 6:     return std::make_unique<SpacePanel> (shared);
        case 7:     return std::make_unique<TonePanel> (shared);
        case 8:     return std::make_unique<EvolvePanel> (shared);
        default:    return std::make_unique<RoutingPanel> (shared);
    }
}

} // namespace vox::ui

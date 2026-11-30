#include "Display.h"

namespace vox::ui
{

namespace
{
    constexpr float kLowHz = 50.0f, kSpan = 320.0f;          // the frequency axis: 50 Hz .. 16 kHz
    const char* const viewNames[] { "NEBULA", "WAVE", "SPECTRUM", "STEREO" };

    float levelToHeight (float magnitude)       // -84 dB .. -12 dB
    {
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (magnitude, -120.0f) + 84.0f) / 72.0f);
    }

    juce::ColourGradient acrossSpectrum (juce::Rectangle<float> area, float alpha)
    {
        juce::ColourGradient grad (col::spectrum (0.0f).withAlpha (alpha), area.getX(), 0.0f,
                                   col::spectrum (1.0f).withAlpha (alpha), area.getRight(), 0.0f, false);
        grad.addColour (0.34, col::spectrum (0.34f).withAlpha (alpha));
        grad.addColour (0.66, col::spectrum (0.66f).withAlpha (alpha));
        return grad;
    }
}

Display::Display (Shared& s) : shared (s), proc (s.processor)
{
    for (int i = 0; i < kFftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kFftSize);

    juce::Random random (4711);

    for (auto& sp : sparks)
    {
        sp.x = random.nextFloat();
        sp.y = random.nextFloat();
        sp.speed = 0.3f + random.nextFloat();
        sp.phase = juce::MathConstants<float>::twoPi * random.nextFloat();
        const float d = random.nextFloat();
        sp.size = 0.5f + 1.3f * d * d;
    }

    view = juce::jlimit (0, (int) kNumViews - 1, proc.getUiView());
    setOpaque (true);
}

void Display::setView (int v)
{
    view = juce::jlimit (0, (int) kNumViews - 1, v);
    proc.setUiView (view);
    repaint();
}

void Display::resized()
{
}

juce::Rectangle<float> Display::tabArea (int index) const
{
    const float w = 74.0f;
    return { (float) getWidth() - 14.0f - (float) (kNumViews - index) * w, 9.0f, w, 20.0f };
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < kNumViews; ++i)
        if (tabArea (i).contains (e.position))
        {
            setView (i);
            return;
        }

    // anywhere else: on to the next view
    if (e.position.y > 34.0f)
        setView ((view + 1) % kNumViews);
}

void Display::mouseMove (const juce::MouseEvent& e)
{
    int over = -1;

    for (int i = 0; i < kNumViews; ++i)
        if (tabArea (i).contains (e.position))
            over = i;

    if (over != hoverTab)
    {
        hoverTab = over;
        repaint();
    }
}

void Display::mouseExit (const juce::MouseEvent&)
{
    hoverTab = -1;
}

// =======================================================================================
void Display::tick()
{
    auto& tel = proc.engine.telemetry;

    const auto beat = tel.heartbeat.load (std::memory_order_relaxed);
    quietTicks = beat == lastHeartbeat ? quietTicks + 1 : 0;
    lastHeartbeat = beat;
    alive = quietTicks < 8;

    const int mask = Telemetry::kScope - 1;
    const int pos = tel.scopePos.load (std::memory_order_relaxed);
    const int fresh = alive ? ((pos - lastScopePos) & mask) : 0;
    lastScopePos = pos;

    // ---- how loud voice and effect were since the last look
    float inPeak = 0.0f, wetPeak = 0.0f;

    for (int i = 0; i < fresh; ++i)
    {
        const auto at = (size_t) ((pos - i) & mask);
        inPeak = juce::jmax (inPeak, std::abs (tel.input[at].load (std::memory_order_relaxed)));
        wetPeak = juce::jmax (wetPeak, std::abs (tel.wet[at].load (std::memory_order_relaxed)));
    }

    inHistory[(size_t) historyPos] = inPeak;
    wetHistory[(size_t) historyPos] = wetPeak;
    historyPos = (historyPos + 1) % kHistory;
    inLevel += 0.3f * (inPeak - inLevel);
    wetLevel += 0.22f * (wetPeak - wetLevel);

    // ---- spectra
    const float binHz = (float) proc.engine.getSampleRate() / (float) kFftSize;

    const auto analyse = [&] (const std::array<std::atomic<float>, Telemetry::kScope>& ring, std::array<float, kBands>& bands)
    {
        for (int i = 0; i < kFftSize; ++i)
            work[(size_t) i] = alive ? ring[(size_t) ((pos - kFftSize + 1 + i) & mask)].load (std::memory_order_relaxed) * window[(size_t) i] : 0.0f;

        std::fill (work.begin() + kFftSize, work.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (work.data());

        for (int b = 0; b < kBands; ++b)
        {
            const float lo = kLowHz * std::pow (kSpan, (float) b / (float) kBands);
            const float hi = kLowHz * std::pow (kSpan, (float) (b + 1) / (float) kBands);
            const int k0 = juce::jlimit (1, kFftSize / 2 - 2, (int) (lo / binHz));
            const int k1 = juce::jlimit (k0 + 1, kFftSize / 2 - 1, (int) (hi / binHz) + 1);

            float m = 0.0f;
            for (int k = k0; k < k1; ++k)
                m = juce::jmax (m, work[(size_t) k]);

            const float v = levelToHeight (m * 4.0f / (float) kFftSize);
            auto& held = bands[(size_t) b];
            held += (v > held ? 0.6f : 0.14f) * (v - held);
        }
    };

    analyse (tel.input, inBands);
    analyse (tel.wet, wetBands);

    frozenGate = alive ? tel.frozenGate.load (std::memory_order_relaxed) : 0.0f;

    for (int b = 0; b < kBands; ++b)
    {
        const float target = frozenGate > 0.01f ? levelToHeight (proc.engine.frozen.getDisplayBin (b)) * frozenGate : 0.0f;
        frozenBands[(size_t) b] += 0.2f * (target - frozenBands[(size_t) b]);
    }

    // ---- where the sound is between the speakers
    for (int i = 0; i < kDots; ++i)
    {
        const auto at = (size_t) ((pos - i * 2) & mask);
        const float l = alive ? tel.outLeft[at].load (std::memory_order_relaxed) : 0.0f;
        const float r = alive ? tel.outRight[at].load (std::memory_order_relaxed) : 0.0f;
        dots[(size_t) i] = { (l - r) * 0.7071f, (l + r) * 0.7071f };
    }

    correlation += 0.2f * ((alive ? tel.correlation.load (std::memory_order_relaxed) : 1.0f) - correlation);
    shimmerNow += 0.1f * (tel.shown[(size_t) vox::shimmer].load (std::memory_order_relaxed) - shimmerNow);
    tank += 0.2f * ((alive ? tel.tankLevel.load (std::memory_order_relaxed) : 0.0f) - tank);

    // ---- sparks drift upwards, faster while the tail is alive
    const float lift = 0.0012f + 0.010f * juce::jlimit (0.0f, 1.0f, wetLevel * 4.0f);

    for (auto& sp : sparks)
    {
        sp.y -= sp.speed * lift;
        sp.phase += 0.06f * sp.speed;

        if (sp.y < -0.02f)
        {
            sp.y = 1.02f;
            sp.x = std::fmod (sp.x + 0.6180339f, 1.0f);
        }
    }

    drift += 0.0011f;
    if (drift > juce::MathConstants<float>::twoPi) drift -= juce::MathConstants<float>::twoPi;

    repaint();
}

// =======================================================================================
juce::Path Display::bandCurve (const float* values, juce::Rectangle<float> area, float gain, bool closed) const
{
    juce::Path p;
    const auto point = [&] (int i)
    {
        return juce::Point<float> (area.getX() + area.getWidth() * (float) i / (float) (kBands - 1),
                                   area.getBottom() - juce::jlimit (0.0f, 1.0f, values[i] * gain) * area.getHeight());
    };

    auto previous = point (0);

    if (closed)
    {
        p.startNewSubPath (area.getX(), area.getBottom() + 2.0f);
        p.lineTo (previous);
    }
    else
    {
        p.startNewSubPath (previous);
    }

    for (int i = 1; i < kBands; ++i)
    {
        const auto next = point (i);
        const auto mid = (previous + next) * 0.5f;
        p.quadraticTo (previous, mid);
        previous = next;
    }

    p.lineTo (previous);

    if (closed)
    {
        p.lineTo (area.getRight(), area.getBottom() + 2.0f);
        p.closeSubPath();
    }

    return p;
}

void Display::drawSky (juce::Graphics& g, juce::Rectangle<float> b)
{
    g.fillAll (col::space);

    const auto& sky = art().nebula;

    if (sky.isValid())
    {
        // the sky is larger than the window and turns very slowly behind it
        const float w = 1024.0f, h = 384.0f;
        const float x = b.getCentreX() - 0.5f * w + 120.0f * std::sin (drift);
        const float y = b.getCentreY() - 0.5f * h + 30.0f * std::cos (drift * 0.7f);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (sky, juce::Rectangle<float> (x, y, w, h));
    }

    // the sound lights the cloud from below
    const float light = juce::jlimit (0.0f, 1.0f, wetLevel * 3.0f + tank * 0.6f);

    if (light > 0.01f)
    {
        const juce::Point<float> c (b.getCentreX(), b.getBottom() + b.getHeight() * 0.35f);
        g.setGradientFill (juce::ColourGradient (col::magenta.withAlpha (0.30f * light), c.x, c.y,
                                                 col::purple.withAlpha (0.0f), c.x, c.y - b.getHeight() * 1.25f, true));
        g.fillRect (b);
    }
}

void Display::drawNebula (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto area = b.withTrimmedTop (44.0f);

    // ---- the effect: an aurora over the horizon
    {
        const auto fill = bandCurve (wetBands.data(), area, 0.92f, true);
        g.setGradientFill (acrossSpectrum (area, 0.34f));
        g.fillPath (fill);

        // brighter towards the ground
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (fill);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, area.getY() + area.getHeight() * 0.3f,
                                                 col::magenta.withAlpha (0.30f), 0.0f, area.getBottom(), false));
        g.fillRect (area);
    }

    {
        const auto edge = bandCurve (wetBands.data(), area, 0.92f, false);
        g.setGradientFill (acrossSpectrum (area, 0.22f));
        g.strokePath (edge, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (acrossSpectrum (area, 0.95f));
        g.strokePath (edge, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---- what FREEZE holds: ice
    if (frozenGate > 0.01f)
    {
        const auto fill = bandCurve (frozenBands.data(), area, 0.92f, true);
        g.setColour (col::ice.withAlpha (0.16f * frozenGate));
        g.fillPath (fill);

        const auto edge = bandCurve (frozenBands.data(), area, 0.92f, false);
        g.setColour (col::ice.withAlpha (0.25f * frozenGate));
        g.strokePath (edge, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::ice.withAlpha (0.95f * frozenGate));
        g.strokePath (edge, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---- the voice: a fine line
    {
        const auto line = bandCurve (inBands.data(), area, 0.92f, false);
        g.setColour (col::star.withAlpha (0.78f));
        g.strokePath (line, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---- shimmer: sparks rising out of the tail
    const float amount = (0.12f + 0.88f * shimmerNow) * juce::jlimit (0.12f, 1.0f, wetLevel * 5.0f + 0.12f);

    for (const auto& sp : sparks)
    {
        const float x = b.getX() + sp.x * b.getWidth();
        const float y = b.getY() + sp.y * b.getHeight();
        const float twinkle = 0.45f + 0.55f * std::sin (sp.phase);
        const float alpha = juce::jlimit (0.0f, 1.0f, amount * twinkle * (0.4f + 0.6f * sp.y));
        const auto tint = col::spectrum (sp.x);

        if (sp.size > 1.2f)
        {
            const float halo = sp.size * 3.5f;
            g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.35f * alpha), x, y, tint.withAlpha (0.0f), x + halo, y, true));
            g.fillEllipse (x - halo, y - halo, 2.0f * halo, 2.0f * halo);
        }

        g.setColour (col::star.withAlpha (alpha));
        g.fillEllipse (x - sp.size, y - sp.size, 2.0f * sp.size, 2.0f * sp.size);
    }
}

void Display::drawWave (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto area = b.withTrimmedTop (40.0f).reduced (18.0f, 8.0f);
    const float voiceY = area.getY() + area.getHeight() * 0.27f;
    const float tailY = area.getY() + area.getHeight() * 0.74f;
    const float half = area.getHeight() * 0.23f;

    // one line per second
    g.setColour (col::star.withAlpha (0.06f));
    const float perSecond = area.getWidth() / ((float) kHistory / 30.0f);

    for (float x = area.getRight(); x > area.getX(); x -= perSecond)
        g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));

    g.setColour (col::star.withAlpha (0.10f));
    g.fillRect (juce::Rectangle<float> (area.getX(), voiceY, area.getWidth(), 1.0f));
    g.fillRect (juce::Rectangle<float> (area.getX(), tailY, area.getWidth(), 1.0f));

    const auto shape = [&] (const std::array<float, kHistory>& history, float centre)
    {
        juce::Path p;
        std::array<float, kHistory> heights;

        for (int i = 0; i < kHistory; ++i)
        {
            const float v = history[(size_t) ((historyPos + i) % kHistory)];       // oldest first
            heights[(size_t) i] = half * juce::jlimit (0.0f, 1.0f, std::pow (v, 0.55f) * 1.15f) + 0.6f;
        }

        const float step = area.getWidth() / (float) (kHistory - 1);
        p.startNewSubPath (area.getX(), centre - heights[0]);

        for (int i = 1; i < kHistory; ++i)
            p.lineTo (area.getX() + step * (float) i, centre - heights[(size_t) i]);

        for (int i = kHistory - 1; i >= 0; --i)
            p.lineTo (area.getX() + step * (float) i, centre + heights[(size_t) i]);

        p.closeSubPath();
        return p;
    };

    const auto voice = shape (inHistory, voiceY);
    g.setGradientFill (juce::ColourGradient (col::pink.withAlpha (0.25f), area.getX(), 0.0f, col::pink.withAlpha (0.9f), area.getRight(), 0.0f, false));
    g.fillPath (voice);

    const auto tail = shape (wetHistory, tailY);
    g.setGradientFill (juce::ColourGradient (col::purple.withAlpha (0.22f), area.getX(), 0.0f, col::spectrum (0.85f).withAlpha (0.9f), area.getRight(), 0.0f, false));
    g.fillPath (tail);

    g.setFont (capsFont (9.5f));
    g.setColour (col::starDim);
    g.drawText ("VOICE", juce::Rectangle<float> (area.getX(), voiceY - half - 13.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("TAIL", juce::Rectangle<float> (area.getX(), tailY - half - 13.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);
    g.setColour (col::starFaint);
    g.drawText ("NOW", juce::Rectangle<float> (area.getRight() - 60.0f, area.getBottom() - 11.0f, 60.0f, 11.0f), juce::Justification::centredRight, false);
    g.drawText ("8 S AGO", juce::Rectangle<float> (area.getX(), area.getBottom() - 11.0f, 80.0f, 11.0f), juce::Justification::centredLeft, false);
}

void Display::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto area = b.withTrimmedTop (42.0f).withTrimmedBottom (16.0f).reduced (18.0f, 0.0f);
    const float logSpan = std::log (kSpan);

    g.setFont (capsFont (9.0f));

    for (float hz : { 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = area.getX() + area.getWidth() * std::log (hz / kLowHz) / logSpan;
        const bool major = hz == 100.0f || hz == 1000.0f || hz == 10000.0f;
        g.setColour (col::star.withAlpha (major ? 0.12f : 0.05f));
        g.fillRect (juce::Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));

        if (major)
        {
            g.setColour (col::starFaint);
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "K" : juce::String ((int) hz),
                        juce::Rectangle<float> (x - 20.0f, area.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred, false);
        }
    }

    for (float db : { -24.0f, -48.0f, -72.0f })
    {
        const float y = area.getBottom() - area.getHeight() * (db + 84.0f) / 72.0f;
        g.setColour (col::star.withAlpha (0.06f));
        g.fillRect (juce::Rectangle<float> (area.getX(), y, area.getWidth(), 1.0f));
        g.setColour (col::starFaint);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX() + 2.0f, y - 12.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
    }

    g.setGradientFill (acrossSpectrum (area, 0.30f));
    g.fillPath (bandCurve (wetBands.data(), area, 1.0f, true));
    g.setGradientFill (acrossSpectrum (area, 0.95f));
    g.strokePath (bandCurve (wetBands.data(), area, 1.0f, false), juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (frozenGate > 0.01f)
    {
        g.setColour (col::ice.withAlpha (0.9f * frozenGate));
        g.strokePath (bandCurve (frozenBands.data(), area, 1.0f, false), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (col::star.withAlpha (0.85f));
    g.strokePath (bandCurve (inBands.data(), area, 1.0f, false), juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Display::drawStereo (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto area = b.withTrimmedTop (38.0f).reduced (18.0f, 8.0f);
    const float radius = area.getHeight() * 0.5f - 2.0f;
    const juce::Point<float> c (area.getCentreX() - 70.0f, area.getCentreY());

    // ---- the field
    g.setColour (col::star.withAlpha (0.10f));
    g.drawEllipse (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, 1.0f);
    g.drawEllipse (c.x - radius * 0.5f, c.y - radius * 0.5f, radius, radius, 1.0f);
    g.setColour (col::star.withAlpha (0.07f));
    g.drawLine (c.x - radius * 0.7071f, c.y - radius * 0.7071f, c.x + radius * 0.7071f, c.y + radius * 0.7071f, 1.0f);
    g.drawLine (c.x + radius * 0.7071f, c.y - radius * 0.7071f, c.x - radius * 0.7071f, c.y + radius * 0.7071f, 1.0f);
    g.drawLine (c.x, c.y - radius, c.x, c.y + radius, 1.0f);

    g.setFont (capsFont (9.0f));
    g.setColour (col::starFaint);
    g.drawText ("L", juce::Rectangle<float> (c.x - radius * 0.7071f - 16.0f, c.y - radius * 0.7071f - 10.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (c.x + radius * 0.7071f + 2.0f, c.y - radius * 0.7071f - 10.0f, 14.0f, 12.0f), juce::Justification::centred, false);
    g.drawText ("MONO", juce::Rectangle<float> (c.x - 20.0f, c.y - radius - 1.0f, 40.0f, 10.0f), juce::Justification::centred, false);

    // ---- the sound: the louder it is, the further out
    float peak = 0.02f;
    for (const auto& d : dots)
        peak = juce::jmax (peak, std::abs (d.x), std::abs (d.y));

    const float gain = radius * 0.9f / juce::jmax (0.05f, peak);

    for (int i = 0; i < kDots; ++i)
    {
        const auto& d = dots[(size_t) i];
        const float x = c.x + juce::jlimit (-radius, radius, d.x * gain);
        const float y = c.y - juce::jlimit (-radius, radius, d.y * gain);
        const float age = 1.0f - (float) i / (float) kDots;
        g.setColour (col::spectrum (0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, d.x * gain / radius)).withAlpha (0.10f + 0.5f * age));
        g.fillEllipse (x - 1.1f, y - 1.1f, 2.2f, 2.2f);
    }

    // ---- how well it survives mono
    const auto bar = juce::Rectangle<float> (c.x + radius + 60.0f, area.getCentreY() - 5.0f, juce::jmax (120.0f, area.getRight() - (c.x + radius + 60.0f) - 10.0f), 10.0f);
    g.setColour (col::star.withAlpha (0.10f));
    g.fillRoundedRectangle (bar, 5.0f);
    g.setGradientFill (juce::ColourGradient (col::hot.withAlpha (0.8f), bar.getX(), 0.0f, col::ice.withAlpha (0.9f), bar.getRight(), 0.0f, false));
    const float at = bar.getX() + bar.getWidth() * (correlation + 1.0f) * 0.5f;
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (bar.getCentreX(), at), bar.getY(), std::abs (at - bar.getCentreX()), bar.getHeight()), 5.0f);
    g.setColour (col::star);
    g.fillRect (juce::Rectangle<float> (at - 1.0f, bar.getY() - 3.0f, 2.0f, bar.getHeight() + 6.0f));

    g.setColour (col::starFaint);
    g.drawText ("-1", bar.withY (bar.getBottom() + 5.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("+1", bar.withY (bar.getBottom() + 5.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("0", bar.withY (bar.getBottom() + 5.0f).withHeight (11.0f), juce::Justification::centred, false);

    drawGlowText (g, "CORRELATION  " + juce::String (correlation, 2), bar.withY (bar.getY() - 22.0f).withHeight (14.0f),
                  juce::Justification::centredLeft, monoFont (11.0f), col::star);

    const auto& w = info (vox::width);
    g.setFont (monoFont (10.5f));
    g.setColour (col::starDim);
    g.drawText ("WIDTH  " + formatValue (vox::width, w.fromNorm (proc.engine.telemetry.shown[(size_t) vox::width].load (std::memory_order_relaxed))),
                bar.withY (bar.getBottom() + 26.0f).withHeight (13.0f), juce::Justification::centredLeft, false);
}

void Display::drawHeader (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto& tel = proc.engine.telemetry;
    const auto shown = [&] (int index)
    {
        const float n = alive ? tel.shown[(size_t) index].load (std::memory_order_relaxed) : info (index).toNorm (proc.getReal (index));
        return formatValue (index, info (index).fromNorm (n));
    };

    // ---- what is sounding, in words
    float x = b.getX() + 16.0f;
    const float y = b.getY() + 8.0f;
    const auto title = reverbAlgorithmNames()[juce::jlimit (0, reverbAlgorithmNames().size() - 1, juce::roundToInt (proc.getReal (vox::revAlgo)))].toUpperCase();
    const auto titleFont = font (FontKind::bold, 12.5f, 0.04f);

    drawGlowText (g, title, juce::Rectangle<float> (x, y, 220.0f, 20.0f), juce::Justification::centredLeft, titleFont, col::star);
    x += textWidth (titleFont, title) + 14.0f;

    const auto item = [&] (const juce::String& name, const juce::String& value)
    {
        const auto f = capsFont (9.2f);
        g.setFont (f);
        g.setColour (col::starFaint);
        g.drawText (name, juce::Rectangle<float> (x, y, 80.0f, 20.0f), juce::Justification::centredLeft, false);
        x += textWidth (f, name) + 6.0f;

        const auto vf = monoFont (11.0f);
        g.setFont (vf);
        g.setColour (col::star.withAlpha (0.92f));
        g.drawText (value, juce::Rectangle<float> (x, y, 90.0f, 20.0f), juce::Justification::centredLeft, false);
        x += textWidth (vf, value) + 13.0f;
    };

    item ("DECAY", shown (vox::decay));
    item ("PITCH", shown (vox::pitch));
    item ("SHIMMER", shown (vox::shimmer));

    // ---- the views
    for (int i = 0; i < kNumViews; ++i)
    {
        const auto area = tabArea (i);
        const bool current = i == view;
        g.setFont (capsFont (9.4f));
        g.setColour (current ? col::star : (i == hoverTab ? col::starDim : col::starFaint));
        g.drawText (viewNames[i], area, juce::Justification::centred, false);

        if (current)
        {
            const auto line = juce::Rectangle<float> (area.getCentreX() - 12.0f, area.getBottom() - 1.0f, 24.0f, 2.0f);
            g.setGradientFill (accentGradient (line));
            g.fillRoundedRectangle (line, 1.0f);
        }
    }

    // ---- states worth knowing about
    float badgeX = b.getX() + 16.0f;
    const float badgeY = b.getBottom() - 22.0f;

    const auto badge = [&] (const juce::String& text, juce::Colour colour, float brightness)
    {
        const auto f = capsFont (9.2f);

        // (a dark pill behind it: the curves of the display run through this corner)
        g.setColour (col::space.withAlpha (0.62f));
        g.fillRoundedRectangle (badgeX - 6.0f, badgeY - 2.5f, textWidth (f, text) + 27.0f, 19.0f, 9.5f);

        drawLed (g, { badgeX + 4.0f, badgeY + 7.0f }, 3.0f, colour, brightness);
        drawGlowText (g, text, juce::Rectangle<float> (badgeX + 13.0f, badgeY, 200.0f, 14.0f), juce::Justification::centredLeft, f, colour.brighter (0.3f));
        badgeX += textWidth (f, text) + 30.0f;
    };

    if (frozenGate > 0.02f)
        badge ("FROZEN UNIVERSE", col::ice, frozenGate);

    if (alive && tel.bloomLevel.load (std::memory_order_relaxed) > 0.03f)
        badge ("BLOOM " + juce::String (juce::roundToInt (tel.bloomLevel.load (std::memory_order_relaxed) * 100.0f)), col::pink, tel.bloomLevel.load (std::memory_order_relaxed));

    if (alive && proc.getReal (vox::evOn) >= 0.5f)
        badge ("EVOLVE " + juce::String (juce::roundToInt (tel.evolvePhase.load (std::memory_order_relaxed) * 100.0f)) + " %", col::purple, 0.4f + 0.6f * tel.evolveValue.load (std::memory_order_relaxed));

    if (! alive)
    {
        g.setFont (capsFont (9.2f));
        g.setColour (col::starFaint);
        g.drawText ("WAITING FOR AUDIO", juce::Rectangle<float> (b.getRight() - 200.0f, badgeY, 184.0f, 14.0f), juce::Justification::centredRight, false);
    }
}

void Display::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    constexpr float corner = 10.0f;

    // the window has round corners: what shows there is the rim, and the rim is part of the faceplate
    if (const auto& plate = art().faceplate; plate.isValid())
    {
        juce::Path corners;
        corners.addRectangle (b.getX(), b.getY(), corner, corner);
        corners.addRectangle (b.getRight() - corner, b.getY(), corner, corner);
        corners.addRectangle (b.getX(), b.getBottom() - corner, corner, corner);
        corners.addRectangle (b.getRight() - corner, b.getBottom() - corner, corner, corner);

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (corners);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (plate, juce::Rectangle<float> ((float) -getX(), (float) -getY(), (float) layout::kWidth, (float) layout::kHeight));
    }

    juce::Path glass;
    glass.addRoundedRectangle (b, corner);
    g.reduceClipRegion (glass);

    drawSky (g, b);

    switch (view)
    {
        case wave:      drawWave (g, b); break;
        case spectrum:  drawSpectrum (g, b); break;
        case stereo:    drawStereo (g, b); break;
        case nebula:
        default:        drawNebula (g, b); break;
    }

    // a little darkness under the legend, so it reads over any sky
    g.setGradientFill (juce::ColourGradient (col::space.withAlpha (0.72f), 0.0f, b.getY(), col::space.withAlpha (0.0f), 0.0f, b.getY() + 44.0f, false));
    g.fillRect (b.withHeight (44.0f));

    drawHeader (g, b);

    // ---- the glass itself: the shade of the rim along its edges, the window overhead reflected in it
    if (const auto& pane = art().glassMain; pane.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (pane, b);
    }
}

} // namespace vox::ui

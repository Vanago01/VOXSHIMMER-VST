#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier stateType { "VOXSHIMMER" };
    const juce::Identifier extraType { "EXTRA" };
    const juce::Identifier cornerType { "CORNER" };
    const juce::Identifier midiType { "MIDI" };
    const juce::Identifier paramType { "PARAM" };

    constexpr int kMaxStateBytes = 4 * 1024 * 1024;

    juce::String floatsToText (const float* values, int count)
    {
        juce::StringArray parts;
        parts.ensureStorageAllocated (count);

        for (int i = 0; i < count; ++i)
            parts.add (juce::String (values[i], 4));

        return parts.joinIntoString (" ");
    }

    /** Reads exactly count numbers; anything else leaves the destination alone. */
    bool textToFloats (const juce::String& text, float* dest, int count, float lowest, float highest)
    {
        if (text.length() > count * 16)
            return false;

        juce::StringArray parts;
        parts.addTokens (text, " ", "");
        parts.removeEmptyStrings();

        if (parts.size() != count)
            return false;

        for (int i = 0; i < count; ++i)
        {
            const float v = parts[i].getFloatValue();
            dest[i] = std::isfinite (v) ? juce::jlimit (lowest, highest, v) : 0.0f;
        }

        return true;
    }
}

// =======================================================================================
VoxShimmerProcessor::VoxShimmerProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                                       .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, stateType, vox::createParameterLayout())
{
    for (int i = 0; i < vox::kNumParams; ++i)
    {
        params[(size_t) i] = apvts.getParameter (vox::info (i).id);
        jassert (params[(size_t) i] != nullptr);
    }

    for (auto& m : ccToParam)   m.store (-1, std::memory_order_relaxed);
    for (auto& v : ccValue)     v.store (-1.0f, std::memory_order_relaxed);

    engine.attach (apvts);
    bypassParameter = params[(size_t) vox::bypass];

    presets = std::make_unique<vox::PresetManager> (*this);

    if (! presets->getEntries().empty())
        presets->load (0);

    undoManager.clearUndoHistory();
    startTimerHz (30);
}

VoxShimmerProcessor::~VoxShimmerProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    presets->onChange = nullptr;
}

// =======================================================================================
void VoxShimmerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);

    scratchSize = juce::jmax (64, samplesPerBlock);

    for (auto& s : scratch)
        s.assign ((size_t) scratchSize, 0.0f);

    setLatencySamples (0);
}

void VoxShimmerProcessor::releaseResources()
{
}

void VoxShimmerProcessor::reset()
{
    engine.requestReset();          // the host has stopped: no old tail may come back
}

bool VoxShimmerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    // mono -> mono, mono -> stereo, stereo -> stereo
    if (! (in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo())))
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);

        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

// =======================================================================================
void VoxShimmerProcessor::handleController (int number, int value) noexcept
{
    if (number < 0 || number > 127)
        return;

    const int learning = learnParam.load (std::memory_order_relaxed);

    if (learning >= 0 && learning < vox::kNumParams)
    {
        for (auto& m : ccToParam)
            if (m.load (std::memory_order_relaxed) == learning)
                m.store (-1, std::memory_order_relaxed);

        ccToParam[(size_t) number].store (learning, std::memory_order_relaxed);
        learnParam.store (-1, std::memory_order_relaxed);
    }

    if (ccToParam[(size_t) number].load (std::memory_order_relaxed) >= 0)
        ccValue[(size_t) number].store ((float) juce::jlimit (0, 127, value) / 127.0f, std::memory_order_relaxed);
}

void VoxShimmerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getMainBusNumInputChannels();
    const int numOut = getMainBusNumOutputChannels();

    for (const auto meta : midi)
    {
        const auto message = meta.getMessage();

        if (message.isController())
            handleController (message.getControllerNumber(), message.getControllerValue());
    }

    if (numSamples <= 0 || numOut <= 0 || buffer.getNumChannels() <= 0 || scratchSize <= 0)
        return;

    // ---- where the host is
    vox::TransportInfo transport;

    if (auto* hostPlayHead = getPlayHead())
    {
        if (const auto position = hostPlayHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
                transport.bpm = *bpm;

            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.ppqValid = true;
            }

            if (const auto signature = position->getTimeSignature())
                if (signature->denominator > 0)
                    transport.beatsPerBar = 4.0 * (double) signature->numerator / (double) signature->denominator;

            transport.playing = position->getIsPlaying();
        }
    }

    // hosts have been seen to report a tempo of zero, or a position that is not a number
    if (! std::isfinite (transport.bpm) || transport.bpm < 20.0 || transport.bpm > 999.0)   transport.bpm = 120.0;
    if (! std::isfinite (transport.ppq))                                                    { transport.ppq = 0.0; transport.ppqValid = false; }
    if (! std::isfinite (transport.beatsPerBar) || transport.beatsPerBar < 1.0)             transport.beatsPerBar = 4.0;

    // ---- the side-chain, if one is connected
    const float* sidechain[2] { nullptr, nullptr };

    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            const auto block = getBusBuffer (buffer, true, 1);

            if (block.getNumChannels() > 0)
            {
                sidechain[0] = block.getReadPointer (0);
                sidechain[1] = block.getNumChannels() > 1 ? block.getReadPointer (1) : nullptr;
            }
        }

    const bool stereoIn  = numIn > 1 && buffer.getNumChannels() > 1;
    const bool stereoOut = numOut > 1 && buffer.getNumChannels() > 1;
    const double ppqPerSample = transport.bpm / (60.0 * engine.getSampleRate());

    int offset = 0;

    while (offset < numSamples)
    {
        const int chunk = juce::jmin (numSamples - offset, scratchSize);
        float* l = scratch[0].data();
        float* r = scratch[1].data();

        if (numIn == 0)
        {
            juce::FloatVectorOperations::clear (l, chunk);
            juce::FloatVectorOperations::clear (r, chunk);
        }
        else
        {
            juce::FloatVectorOperations::copy (l, buffer.getReadPointer (0, offset), chunk);
            juce::FloatVectorOperations::copy (r, buffer.getReadPointer (stereoIn ? 1 : 0, offset), chunk);
        }

        // (copied first: an output channel may share its memory with a side-chain channel)
        const float* scL = nullptr;
        const float* scR = nullptr;

        if (sidechain[0] != nullptr)
        {
            juce::FloatVectorOperations::copy (scratch[2].data(), sidechain[0] + offset, chunk);
            scL = scratch[2].data();

            if (sidechain[1] != nullptr)
            {
                juce::FloatVectorOperations::copy (scratch[3].data(), sidechain[1] + offset, chunk);
                scR = scratch[3].data();
            }
        }

        engine.process (l, r, scL, scR, chunk, transport);
        transport.ppq += ppqPerSample * (double) chunk;

        if (stereoOut)
        {
            juce::FloatVectorOperations::copy (buffer.getWritePointer (0, offset), l, chunk);
            juce::FloatVectorOperations::copy (buffer.getWritePointer (1, offset), r, chunk);
        }
        else
        {
            auto* dst = buffer.getWritePointer (0, offset);

            for (int i = 0; i < chunk; ++i)
                dst[i] = 0.5f * (l[i] + r[i]);
        }

        offset += chunk;
    }

    for (int ch = numOut; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

// =======================================================================================
juce::AudioProcessorEditor* VoxShimmerProcessor::createEditor()
{
    return new VoxShimmerEditor (*this);
}

// =======================================================================================
//  parameters on the message thread
// =======================================================================================
void VoxShimmerProcessor::setNorm (int index, float normalised)
{
    auto* p = params[(size_t) index];
    const float v = juce::jlimit (0.0f, 1.0f, normalised);

    if (std::abs (p->getValue() - v) > 1.0e-7f)
        p->setValueNotifyingHost (v);
}

void VoxShimmerProcessor::setReal (int index, float realValue)
{
    setNorm (index, vox::info (index).toNorm (realValue));
}

void VoxShimmerProcessor::undo()
{
    flushParameterChanges();
    undoManager.undo();
}

void VoxShimmerProcessor::redo()
{
    flushParameterChanges();
    undoManager.redo();
}

double VoxShimmerProcessor::parameterChecksum() const noexcept
{
    double sum = 0.0;

    for (int i = 0; i < vox::kNumParams; ++i)
        if ((vox::info (i).flags & vox::flagNoPreset) == 0)
            sum += (double) params[(size_t) i]->getValue() * (double) (i + 3);

    return sum;
}

void VoxShimmerProcessor::presetWasLoaded()
{
    loadedChecksum = parameterChecksum();
    checksumCountdown = 8;
}

void VoxShimmerProcessor::timerCallback()
{
    // ---- controllers that arrived on the audio thread
    for (int cc = 0; cc < 128; ++cc)
    {
        const float v = ccValue[(size_t) cc].exchange (-1.0f, std::memory_order_relaxed);

        if (v < 0.0f)
            continue;

        const int index = ccToParam[(size_t) cc].load (std::memory_order_relaxed);

        if (index >= 0 && index < vox::kNumParams)
        {
            const auto& p = vox::info (index);
            setNorm (index, p.kind == vox::Kind::toggle ? (v >= 0.5f ? 1.0f : 0.0f) : v);
        }
    }

    // ---- has the sound moved away from the preset it came from?
    if (--checksumCountdown <= 0)
    {
        checksumCountdown = 8;

        if (! presets->isModified() && std::abs (parameterChecksum() - loadedChecksum) > 1.0e-6)
            presets->markModified();
    }
}

// =======================================================================================
//  MORPH and A/B
// =======================================================================================
void VoxShimmerProcessor::storeMorphCorner (int corner)
{
    corner = juce::jlimit (0, vox::MorphBank::kCorners - 1, corner);

    for (int i = 0; i < vox::kNumParams; ++i)
        engine.morph.set (corner, i, params[(size_t) i]->getValue());

    engine.morph.changed();
    presets->markModified();
}

void VoxShimmerProcessor::recallMorphCorner (int corner)
{
    corner = juce::jlimit (0, vox::MorphBank::kCorners - 1, corner);
    undoManager.beginNewTransaction ("Recall corner");

    for (int i = 0; i < vox::kNumParams; ++i)
        if ((vox::info (i).flags & vox::flagMorph) != 0)
            setNorm (i, engine.morph.get (corner, i));

    flushParameterChanges();
}

void VoxShimmerProcessor::switchSlot()
{
    slots[activeSlot] = captureState();
    activeSlot = 1 - activeSlot;

    if (slots[activeSlot].isValid())
        applyStateTree (slots[activeSlot], ApplyMode::snapshot);
}

void VoxShimmerProcessor::copyToOtherSlot()
{
    slots[1 - activeSlot] = captureState();
}

int VoxShimmerProcessor::getCcFor (int paramIndex) const noexcept
{
    for (int cc = 0; cc < 128; ++cc)
        if (ccToParam[(size_t) cc].load (std::memory_order_relaxed) == paramIndex)
            return cc;

    return -1;
}

void VoxShimmerProcessor::clearMidiMapping (int paramIndex) noexcept
{
    for (auto& m : ccToParam)
        if (m.load (std::memory_order_relaxed) == paramIndex)
            m.store (-1, std::memory_order_relaxed);
}

// =======================================================================================
//  state
// =======================================================================================
juce::ValueTree VoxShimmerProcessor::buildExtra() const
{
    juce::ValueTree extra (extraType);

    {
        float points[vox::EvolveCurve::kPoints];

        for (int i = 0; i < vox::EvolveCurve::kPoints; ++i)
            points[i] = engine.evolve.get (i);

        extra.setProperty ("evolve", floatsToText (points, vox::EvolveCurve::kPoints), nullptr);
    }

    for (int l = 0; l < vox::kNumLfos; ++l)
    {
        float points[vox::dsp::ModSources::kCurvePoints];

        for (int i = 0; i < vox::dsp::ModSources::kCurvePoints; ++i)
            points[i] = engine.mods.getCurvePoint (l, i);

        extra.setProperty ("lfo" + juce::String (l), floatsToText (points, vox::dsp::ModSources::kCurvePoints), nullptr);
    }

    // the MORPH corners, as what each one changes against the sound on the controls
    for (int c = 0; c < vox::MorphBank::kCorners; ++c)
    {
        juce::ValueTree corner (cornerType);
        corner.setProperty ("index", c, nullptr);

        for (int i = 0; i < vox::kNumParams; ++i)
        {
            if ((vox::info (i).flags & vox::flagMorph) == 0)
                continue;

            const float v = engine.morph.get (c, i);

            if (std::abs (v - params[(size_t) i]->getValue()) > 1.0e-6f)
            {
                juce::ValueTree p ("P");
                p.setProperty ("id", vox::info (i).id, nullptr);
                p.setProperty ("v", v, nullptr);
                corner.appendChild (p, nullptr);
            }
        }

        extra.appendChild (corner, nullptr);
    }

    for (int cc = 0; cc < 128; ++cc)
    {
        const int index = ccToParam[(size_t) cc].load (std::memory_order_relaxed);

        if (index >= 0 && index < vox::kNumParams)
        {
            juce::ValueTree m (midiType);
            m.setProperty ("cc", cc, nullptr);
            m.setProperty ("id", vox::info (index).id, nullptr);
            extra.appendChild (m, nullptr);
        }
    }

    return extra;
}

/** Call after the parameters are in place: the corners are stored against them. */
void VoxShimmerProcessor::applyExtra (const juce::ValueTree& extra)
{
    // ---- curves
    {
        float points[vox::EvolveCurve::kPoints];
        vox::fillEvolveShape ("", points, vox::EvolveCurve::kPoints);

        if (extra.isValid())
            textToFloats (extra.getProperty ("evolve").toString(), points, vox::EvolveCurve::kPoints, 0.0f, 1.0f);

        for (int i = 0; i < vox::EvolveCurve::kPoints; ++i)
            engine.evolve.set (i, points[i]);
    }

    if (extra.isValid())
        for (int l = 0; l < vox::kNumLfos; ++l)
        {
            float points[vox::dsp::ModSources::kCurvePoints];

            if (textToFloats (extra.getProperty ("lfo" + juce::String (l)).toString(), points,
                              vox::dsp::ModSources::kCurvePoints, -1.0f, 1.0f))
                for (int i = 0; i < vox::dsp::ModSources::kCurvePoints; ++i)
                    engine.mods.setCurvePoint (l, i, points[i]);
        }

    // ---- corners: all four start as the sound on the controls
    for (int c = 0; c < vox::MorphBank::kCorners; ++c)
        for (int i = 0; i < vox::kNumParams; ++i)
            engine.morph.set (c, i, params[(size_t) i]->getValue());

    if (extra.isValid())
    {
        int cornersRead = 0;

        for (const auto& child : extra)
        {
            if (child.hasType (cornerType) && cornersRead < vox::MorphBank::kCorners)
            {
                ++cornersRead;
                const int c = (int) child.getProperty ("index", -1);

                if (c < 0 || c >= vox::MorphBank::kCorners)
                    continue;

                int entries = 0;

                for (const auto& p : child)
                {
                    if (++entries > vox::kNumParams)
                        break;

                    const int index = vox::paramIndex (p.getProperty ("id").toString().substring (0, 64));
                    const float v = (float) (double) p.getProperty ("v", 0.0);

                    if (index >= 0 && std::isfinite (v))
                        engine.morph.set (c, index, v);
                }
            }
        }

        // ---- MIDI map
        for (auto& m : ccToParam)
            m.store (-1, std::memory_order_relaxed);

        int mappings = 0;

        for (const auto& child : extra)
            if (child.hasType (midiType) && ++mappings <= 128)
            {
                const int cc = (int) child.getProperty ("cc", -1);
                const int index = vox::paramIndex (child.getProperty ("id").toString().substring (0, 64));

                if (cc >= 0 && cc < 128 && index >= 0)
                    ccToParam[(size_t) cc].store (index, std::memory_order_relaxed);
            }
    }

    engine.morph.changed();
}

juce::ValueTree VoxShimmerProcessor::captureState()
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName (extraType), nullptr);
    state.appendChild (buildExtra(), nullptr);
    state.setProperty ("pluginVersion", VOX_VERSION_STRING, nullptr);
    presets->saveToState (state);
    return state;
}

void VoxShimmerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state;

    {
        // a state the host has just handed over, which the message thread has not got round
        // to yet, is already "the" state as far as the host is concerned
        const juce::ScopedLock lock (pendingLock);

        if (pendingState.isValid())
            state = pendingState.createCopy();
    }

    if (! state.isValid())
        state = captureState();

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxShimmerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 8 || sizeInBytes > kMaxStateBytes)
        return;

    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (stateType))
        return;

    auto tree = cleaned (*xml);

    if (! tree.isValid())
        return;

    // Hosts restore state from whichever thread suits them; everything a restore touches
    // belongs to the message thread. Without one (a command-line host) it is applied here.
    const auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();

    if (messageManager == nullptr || messageManager->isThisTheMessageThread())
    {
        {
            const juce::ScopedLock lock (pendingLock);
            pendingState = {};
        }

        cancelPendingUpdate();
        applyStateTree (tree, ApplyMode::session);
    }
    else
    {
        {
            const juce::ScopedLock lock (pendingLock);
            pendingState = std::move (tree);
        }

        triggerAsyncUpdate();
    }
}

void VoxShimmerProcessor::handleAsyncUpdate()
{
    juce::ValueTree tree;

    {
        const juce::ScopedLock lock (pendingLock);
        std::swap (tree, pendingState);
    }

    if (tree.isValid())
        applyStateTree (tree, ApplyMode::session);
}

/** A session state comes out of a project file, and a project file can be damaged or come
    from someone else. Only what VOXSHIMMER knows is taken over: its own parameters, once
    each and only as finite numbers, the editor's settings inside their ranges, and the
    extra block, which applyExtra() reads with the same care. */
juce::ValueTree VoxShimmerProcessor::cleaned (const juce::XmlElement& fromHost) const
{
    juce::ValueTree out (stateType);

    const auto number = [&fromHost] (const char* name, double lowest, double highest, double& result)
    {
        if (! fromHost.hasAttribute (name))
            return false;

        const double v = fromHost.getStringAttribute (name).substring (0, 32).getDoubleValue();

        if (! std::isfinite (v) || v < lowest || v > highest)
            return false;

        result = v;
        return true;
    };

    double v = 0.0;
    if (number ("uiScale", 0.0, 4.0, v))    out.setProperty ("uiScale", v, nullptr);
    if (number ("uiTab", 0.0, 15.0, v))     out.setProperty ("uiTab", juce::roundToInt (v), nullptr);
    if (number ("uiView", 0.0, 15.0, v))    out.setProperty ("uiView", juce::roundToInt (v), nullptr);
    if (number ("presetModified", 0.0, 1.0, v)) out.setProperty ("presetModified", v >= 0.5, nullptr);

    out.setProperty ("presetName", fromHost.getStringAttribute ("presetName", "Init").substring (0, 80), nullptr);
    out.setProperty ("presetCategory", fromHost.getStringAttribute ("presetCategory").substring (0, 80), nullptr);

    juce::StringArray seen;

    for (auto* child : fromHost.getChildIterator())
    {
        if (child->hasTagName (paramType.toString()))
        {
            const auto id = child->getStringAttribute ("id").substring (0, 64);

            if (vox::paramIndex (id) < 0 || seen.contains (id))
                continue;

            seen.add (id);
            const double value = child->getStringAttribute ("value").substring (0, 40).getDoubleValue();

            if (child->hasAttribute ("value") && std::isfinite (value))
            {
                juce::ValueTree p (paramType);
                p.setProperty ("id", id, nullptr);
                p.setProperty ("value", value, nullptr);
                out.appendChild (p, nullptr);
            }
        }
        else if (child->hasTagName (extraType.toString()) && ! out.getChildWithName (extraType).isValid())
        {
            out.appendChild (juce::ValueTree::fromXml (*child), nullptr);
        }
    }

    return out;
}

void VoxShimmerProcessor::applyStateTree (const juce::ValueTree& tree, ApplyMode mode)
{
    if (! tree.isValid() || ! tree.hasType (stateType))
        return;

    if (mode == ApplyMode::session)
    {
        apvts.replaceState (tree.createCopy());         // also clears the undo history

        for (auto* p : getParameters())
            if (! std::isfinite (p->getValue()))
                p->setValueNotifyingHost (p->getDefaultValue());
    }
    else
    {
        undoManager.beginNewTransaction (mode == ApplyMode::preset ? "Load preset" : "Switch A/B");

        std::array<float, vox::kNumParams> values;

        for (int i = 0; i < vox::kNumParams; ++i)
            values[(size_t) i] = vox::info (i).def;

        std::array<bool, vox::kNumParams> present {};
        int read = 0;

        for (const auto& child : tree)
            if (child.hasType (paramType) && ++read <= vox::kNumParams * 2)
            {
                const int index = vox::paramIndex (child.getProperty ("id").toString().substring (0, 64));
                const double value = (double) child.getProperty ("value", 0.0);

                if (index >= 0 && std::isfinite (value))
                {
                    values[(size_t) index] = (float) value;
                    present[(size_t) index] = true;
                }
            }

        const bool keepMix = mode == ApplyMode::preset && presets->keepMix();

        for (int i = 0; i < vox::kNumParams; ++i)
        {
            if (mode == ApplyMode::preset)
            {
                if ((vox::info (i).flags & vox::flagNoPreset) != 0)
                    continue;

                if (keepMix && (i == vox::mix || i == vox::dryLevel || i == vox::wetLevel || i == vox::wetOnly))
                    continue;
            }

            setReal (i, values[(size_t) i]);
        }

        flushParameterChanges();
    }

    applyExtra (tree.getChildWithName (extraType));

    if (mode == ApplyMode::session)
    {
        presets->restoreFromState (apvts.state);
        undoManager.clearUndoHistory();
        loadedChecksum = parameterChecksum();
    }

    engine.requestReset();
}

void VoxShimmerProcessor::applyFactoryPreset (const vox::FactoryPreset& preset)
{
    undoManager.beginNewTransaction ("Load preset");

    const bool keepMix = presets != nullptr && presets->keepMix();

    const auto skipped = [keepMix] (int i)
    {
        if ((vox::info (i).flags & vox::flagNoPreset) != 0)
            return true;

        return keepMix && (i == vox::mix || i == vox::dryLevel || i == vox::wetLevel || i == vox::wetOnly);
    };

    std::array<float, vox::kNumParams> values;

    for (int i = 0; i < vox::kNumParams; ++i)
        values[(size_t) i] = skipped (i) ? getReal (i) : vox::info (i).def;

    for (const auto& v : preset.values)
    {
        const int index = vox::paramIndex (v.id);
        jassert (index >= 0);           // a preset names a parameter that does not exist

        if (index >= 0 && ! skipped (index))
            values[(size_t) index] = v.value;
    }

    for (int i = 0; i < vox::kNumParams; ++i)
        if (! skipped (i))
            setReal (i, values[(size_t) i]);

    flushParameterChanges();

    // ---- EVOLVE curve and the four corners of the MORPH pad
    {
        float points[vox::EvolveCurve::kPoints];
        vox::fillEvolveShape (preset.evolveShape, points, vox::EvolveCurve::kPoints);

        for (int i = 0; i < vox::EvolveCurve::kPoints; ++i)
            engine.evolve.set (i, points[i]);
    }

    const std::vector<vox::PresetValue>* corners[vox::MorphBank::kCorners] { nullptr, &preset.morphB, &preset.morphC, &preset.morphD };

    for (int c = 0; c < vox::MorphBank::kCorners; ++c)
    {
        for (int i = 0; i < vox::kNumParams; ++i)
            engine.morph.set (c, i, params[(size_t) i]->getValue());

        if (corners[c] != nullptr)
            for (const auto& v : *corners[c])
            {
                const int index = vox::paramIndex (v.id);
                jassert (index >= 0);

                if (index >= 0)
                    engine.morph.set (c, index, vox::info (index).toNorm (v.value));
            }
    }

    engine.morph.changed();
    engine.requestReset();
}

// =======================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxShimmerProcessor();
}

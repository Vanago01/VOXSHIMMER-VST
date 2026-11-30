#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "DSP/VoxEngine.h"
#include "Params/Params.h"
#include "Presets/PresetManager.h"

/** VOXSHIMMER - Ethereal Vocal Designer.
    "Turn a human voice into an infinite atmosphere." */
class VoxShimmerProcessor : public juce::AudioProcessor,
                            private juce::AsyncUpdater,
                            private juce::Timer
{
public:
    VoxShimmerProcessor();
    ~VoxShimmerProcessor() override;

    // ---- audio --------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override   { return bypassParameter; }

    // ---- editor -------------------------------------------------------------------------
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                                      { return true; }

    // ---- info ---------------------------------------------------------------------------
    const juce::String getName() const override                          { return "VOXSHIMMER"; }
    bool acceptsMidi() const override                                    { return true; }
    bool producesMidi() const override                                   { return false; }
    bool isMidiEffect() const override                                   { return false; }
    double getTailLengthSeconds() const override                         { return 60.0; }

    int getNumPrograms() override                                        { return 1; }
    int getCurrentProgram() override                                     { return 0; }
    void setCurrentProgram (int) override                                {}
    const juce::String getProgramName (int) override                     { return "Default"; }
    void changeProgramName (int, const juce::String&) override           {}

    // ---- state --------------------------------------------------------------------------
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    enum class ApplyMode
    {
        session,        // a state the host hands over: everything, and the undo history starts again
        preset,         // a preset: gain staging and quality settings stay as they are
        snapshot        // the A/B slots: every parameter, undoable
    };

    /** The complete state: parameters, MORPH corners, the EVOLVE curve, LFO shapes, MIDI map. */
    juce::ValueTree captureState();
    void applyStateTree (const juce::ValueTree&, ApplyMode);
    void applyFactoryPreset (const vox::FactoryPreset&);
    void presetWasLoaded();

    // ---- parameters, on the message thread -----------------------------------------------
    juce::RangedAudioParameter* param (int index) const noexcept        { return params[(size_t) index]; }
    float getReal (int index) const noexcept                            { return engine.base (index); }
    float getNorm (int index) const noexcept                            { return params[(size_t) index]->getValue(); }
    void setReal (int index, float realValue);
    void setNorm (int index, float normalised);

    void undo();
    void redo();

    // ---- MORPH -------------------------------------------------------------------------
    /** Makes the current sound corner 0 (A) .. 3 (D) of the MORPH pad. */
    void storeMorphCorner (int corner);
    /** Puts a corner back on the controls, to listen to it or to change it. */
    void recallMorphCorner (int corner);

    // ---- A / B -------------------------------------------------------------------------
    int getActiveSlot() const noexcept                                   { return activeSlot; }
    void switchSlot();
    void copyToOtherSlot();

    // ---- MIDI learn --------------------------------------------------------------------
    void beginMidiLearn (int paramIndex) noexcept                        { learnParam.store (paramIndex, std::memory_order_relaxed); }
    void cancelMidiLearn() noexcept                                      { learnParam.store (-1, std::memory_order_relaxed); }
    int getLearningParam() const noexcept                                { return learnParam.load (std::memory_order_relaxed); }
    int getCcFor (int paramIndex) const noexcept;
    void clearMidiMapping (int paramIndex) noexcept;

    // ---- editor settings that travel with the session ------------------------------------
    double getUiScale() const                { return (double) apvts.state.getProperty ("uiScale", 0.0); }
    void setUiScale (double s)               { apvts.state.setProperty ("uiScale", s, nullptr); }
    int getUiTab() const                     { return (int) apvts.state.getProperty ("uiTab", 0); }
    void setUiTab (int t)                    { apvts.state.setProperty ("uiTab", t, nullptr); }
    int getUiView() const                    { return (int) apvts.state.getProperty ("uiView", 0); }
    void setUiView (int v)                   { apvts.state.setProperty ("uiView", v, nullptr); }

    // ---- shared with the editor ----------------------------------------------------------
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    vox::VoxEngine engine;
    std::unique_ptr<vox::PresetManager> presets;

private:
    void handleAsyncUpdate() override;
    void timerCallback() override;

    void handleController (int number, int value) noexcept;
    juce::ValueTree buildExtra() const;
    void applyExtra (const juce::ValueTree& extra);
    juce::ValueTree cleaned (const juce::XmlElement& fromHost) const;
    void flushParameterChanges()                                         { const auto written = apvts.copyState(); juce::ignoreUnused (written); }
    double parameterChecksum() const noexcept;

    std::array<juce::RangedAudioParameter*, vox::kNumParams> params {};
    juce::AudioProcessorParameter* bypassParameter = nullptr;

    std::vector<float> scratch[4];
    int scratchSize = 0;

    // a state handed over by the host on another thread, waiting for the message thread
    juce::CriticalSection pendingLock;
    juce::ValueTree pendingState;

    juce::ValueTree slots[2];
    int activeSlot = 0;

    std::array<std::atomic<int>, 128> ccToParam;
    std::array<std::atomic<float>, 128> ccValue;
    std::atomic<int> learnParam { -1 };

    double loadedChecksum = 0.0;
    int checksumCountdown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxShimmerProcessor)
};

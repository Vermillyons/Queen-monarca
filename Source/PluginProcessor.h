#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"

class QMProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    QMProcessor();
    ~QMProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return params.getParameter ("bypass"); }

    // Everything below is for the window and runs on the message thread.
    struct Snapshot { std::map<juce::String, float> v; juce::String preset; };
    Snapshot snapshot() const;
    void recall (const Snapshot&);
    void remember (const juce::String& what); // call before an edit
    void undo(); void redo();
    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }
    void loadPreset (int index);
    int presetIndex() const;
    void compare (int slot);
    int slot() const { return ab; }

    juce::AudioProcessorValueTreeState params;
    qm::Meters meters;
    juce::String presetName { "Default" };
    int windowWidth = 1024;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    qm::Settings settings() const;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    juce::ValueTree toTree (const Snapshot&, const juce::Identifier&) const;
    Snapshot fromTree (const juce::ValueTree&) const;

    qm::Engine engine;
    bool prepared = false;
    std::atomic<float> *pIn, *pThr, *pAtt, *pRel, *pFil, *pDrv, *pWgt, *pMak, *pMix, *pByp, *pAuto, *pLink, *pOs;
    std::vector<Snapshot> past, future;
    Snapshot other; int ab = 0;
    juce::String lastEdit; juce::uint32 lastEditTime = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QMProcessor)
};

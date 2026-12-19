#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP.h"

class VoiceTuneProcessor : public juce::AudioProcessor
{
public:
    VoiceTuneProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override
    {
        return new juce::GenericAudioProcessorEditor (*this);   // auto-generated knobs/sliders
    }
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoiceTune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    vt::Core core;
    std::atomic<float> *pShift, *pKey, *pScale, *pSpeed, *pAmount, *pRobot, *pRobotHz, *pMix;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceTuneProcessor)
};

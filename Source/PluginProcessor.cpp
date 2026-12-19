#include "PluginProcessor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout VoiceTuneProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shift", 1 }, "Pitch Shift (semitones)",
                                                  NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key",
                                                   StringArray { "C", "C#", "D", "D#", "E", "F",
                                                                 "F#", "G", "G#", "A", "A#", "B" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale",
                                                   StringArray { "Chromatic", "Major", "Minor" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Retune Speed (ms)",
                                                  NormalisableRange<float> (0.0f, 400.0f, 1.0f, 0.5f), 30.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Correction Amount",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "robot", 1 }, "Robot",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "robotHz", 1 }, "Robot Frequency (Hz)",
                                                  NormalisableRange<float> (20.0f, 400.0f, 1.0f, 0.5f), 80.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Dry/Wet",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    return l;
}

VoiceTuneProcessor::VoiceTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pShift   = apvts.getRawParameterValue ("shift");
    pKey     = apvts.getRawParameterValue ("key");
    pScale   = apvts.getRawParameterValue ("scale");
    pSpeed   = apvts.getRawParameterValue ("speed");
    pAmount  = apvts.getRawParameterValue ("amount");
    pRobot   = apvts.getRawParameterValue ("robot");
    pRobotHz = apvts.getRawParameterValue ("robotHz");
    pMix     = apvts.getRawParameterValue ("mix");
}

bool VoiceTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo())
           && out == layouts.getMainInputChannelSet();
}

void VoiceTuneProcessor::prepareToPlay (double sampleRate, int)
{
    core.prepare (sampleRate, jmax (1, getTotalNumInputChannels()));
    setLatencySamples (core.latency());   // FL Studio compensates automatically
}

void VoiceTuneProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    vt::Params p;
    p.shiftSt = pShift->load();
    p.key     = (int) pKey->load();
    p.scale   = (int) pScale->load();
    p.speedMs = pSpeed->load();
    p.amount  = pAmount->load();
    p.robot   = pRobot->load();
    p.robotHz = pRobotHz->load();
    p.mix     = pMix->load();

    core.process (buffer.getArrayOfWritePointers(),
                  jmin (numIn, buffer.getNumChannels()),
                  buffer.getNumSamples(), p);
}

void VoiceTuneProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void VoiceTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoiceTuneProcessor(); }

// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto number = [&] (const char* id, const char* name, float lo, float hi, float value, const char* unit, int decimals) {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi), value,
            AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
                [decimals, unit = String (unit)] (float v, int) { return String (v, decimals) + " " + unit; })));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::speed, 1 }, "Speed", StringArray { "Slow", "Fast", "Stop" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::ampOn, 1 }, "Amp", true));
    number (ids::drive, "Amp Drive", 0, 100, 50, "%", 0);
    number (ids::horn, "Horn Level", -12, 6, 0, "dB", 1);
    number (ids::direct, "Direct", 0, 60, 15, "%", 0);
    number (ids::distance, "Mic Distance", 30, 60, 42, "cm", 0);
    number (ids::width, "Width", 0, 100, 100, "%", 0);
    number (ids::slow, "Slow Speed", 50, 150, 100, "%", 0);
    number (ids::fast, "Fast Speed", 50, 150, 100, "%", 0);
    number (ids::ramp, "Speed Up Time", 25, 400, 100, "%", 0);
    number (ids::input, "Input", -24, 24, 0, "dB", 1);
    number (ids::output, "Output", -24, 12, 0, "dB", 1);
    number (ids::mix, "Mix", 0, 100, 100, "%", 0);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::model, 1 }, "Model", StringArray { "LazyWheel", "setBfree", "Calf" }, 0));
    number (ids::rampDown, "Slow Down Time", 25, 400, 100, "%", 0);
    return l;
}

constexpr float kMakeup = 0.804f; // LazyWheel's: a chord leaves as loud as it came
} // namespace

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "TommyLeslie", layout())
{
    for (size_t i = 0; i < raw_.size(); ++i)
        raw_[i] = state.getRawParameterValue (ids::all[i]);
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void PluginProcessor::prepareToPlay (double rate, int)
{
    speedParameter_ = int (std::lround (get (ids::speed)));
    rotary_.prepare (rate, Rotary::Speed (speedParameter_), Rotary::Model (std::lround (get (ids::model))));
    apply();
    for (auto* s : { &in_, &out_, &mix_ })
    {
        s->reset (rate, 0.02);
        s->setCurrentAndTargetValue (s->getTargetValue());
    }
    apply();
    for (auto* s : { &in_, &out_, &mix_ })
        s->setCurrentAndTargetValue (s->getTargetValue());
}

void PluginProcessor::apply()
{
    if (const int s = int (std::lround (get (ids::speed))); s != speedParameter_)
        rotary_.setSpeed (Rotary::Speed (speedParameter_ = s));
    rotary_.setModel (Rotary::Model (std::lround (get (ids::model))));
    rotary_.setSpeeds (0.01f * get (ids::slow), 0.01f * get (ids::fast), 0.01f * get (ids::ramp), 0.01f * get (ids::rampDown));
    rotary_.setAmp (get (ids::ampOn) > 0.5f, 0.01f * get (ids::drive));
    rotary_.setMicrophones (get (ids::distance), 0.01f * get (ids::width));
    rotary_.setBalance (get (ids::horn), 0.01f * get (ids::direct));
    in_.setTargetValue (juce::Decibels::decibelsToGain (get (ids::input)));
    out_.setTargetValue (juce::Decibels::decibelsToGain (get (ids::output)));
    mix_.setTargetValue (0.01f * get (ids::mix));
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() < 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    apply();
    int at = 0;
    for (const auto m : midi)
        if (m.getMessage().isControllerOfType (1)) // the modulation wheel: below 64 slow, from 64 fast, at its place in the block
        {
            const int to = juce::jlimit (at, n, m.samplePosition), wanted = m.getMessage().getControllerValue() >= 64 ? Rotary::Fast : Rotary::Slow;
            render (buffer, at, to);
            at = to;
            rotary_.setSpeed (Rotary::Speed (wanted));
            if (wanted != speedParameter_ || fromWheel_.load() >= 0)
            {
                fromWheel_.store (wanted);
                triggerAsyncUpdate();
            }
        }
    render (buffer, at, n);
}

void PluginProcessor::handleAsyncUpdate()
{
    if (const int s = fromWheel_.exchange (-1); s >= 0)
        if (auto* p = state.getParameter (ids::speed))
            p->setValueNotifyingHost (p->convertTo0to1 (float (s)));
}

void PluginProcessor::render (juce::AudioBuffer<float>& buffer, int from, int to)
{
    for (int at = from; at < to; at += Rotary::kChunk)
    {
        const int m = juce::jmin (Rotary::kChunk, to - at);
        float* l = buffer.getWritePointer (0, at);
        float* r = buffer.getWritePointer (1, at);
        for (int i = 0; i < m; ++i)
            mono_[i] = 0.5f * (l[i] + r[i]) * in_.getNextValue(); // a cabinet has one input
        rotary_.process (mono_, left_, right_, m);
        for (int i = 0; i < m; ++i)
        {
            const float mix = mix_.getNextValue(), out = out_.getNextValue();
            l[i] = out * (l[i] + mix * (kMakeup * left_[i] - l[i]));
            r[i] = out * (r[i] + mix * (kMakeup * right_[i] - r[i]));
        }
    }
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (const auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (state.state.getType()))
        state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PluginProcessor(); }

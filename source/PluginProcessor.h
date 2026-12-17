// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Rotary.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace ids
{
    // saved in projects: never renamed, new ones at the end
    inline constexpr const char *speed = "speed", *ampOn = "amp_on", *drive = "amp_drive", *horn = "horn_level", *direct = "direct", *distance = "mic_distance",
                                *width = "mic_width", *slow = "slow_speed", *fast = "fast_speed", *ramp = "ramp", *input = "input", *output = "output", *mix = "mix", *model = "model", *rampDown = "ramp_down";
    inline constexpr std::array all { speed, ampOn, drive, horn, direct, distance, width, slow, fast, ramp, input, output, mix, model, rampDown };
}

class PluginProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    PluginProcessor();
    ~PluginProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    const Rotary& rotary() const { return rotary_; }

private:
    void apply();
    void render (juce::AudioBuffer<float>&, int from, int to);
    void handleAsyncUpdate() override; // the Speed parameter follows CC1

    std::array<std::atomic<float>*, ids::all.size()> raw_ {};
    float get (const char* id) const { return raw_[size_t (std::find (ids::all.begin(), ids::all.end(), id) - ids::all.begin())]->load(); }

    Rotary rotary_;
    juce::SmoothedValue<float> in_, out_, mix_;
    int speedParameter_ = -1; // as last seen: a new value wins over CC1
    std::atomic<int> fromWheel_ { -1 };
    float mono_[Rotary::kChunk] {}, left_[Rotary::kChunk] {}, right_[Rotary::kChunk] {};
};

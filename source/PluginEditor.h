// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"

#include <LookAndFeel.h>

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        std::unique_ptr<State::SliderAttachment> attachment;
    };
    PluginProcessor& processor_;
    tw::LookAndFeel look_;
    std::array<juce::TextButton, 3> speeds_;
    std::unique_ptr<juce::ParameterAttachment> speed_;
    juce::ComboBox model_;
    std::unique_ptr<State::ComboBoxAttachment> modelAttachment_;
    juce::ToggleButton amp_ { "Amp" };
    std::unique_ptr<State::ButtonAttachment> ampAttachment_;
    std::array<Knob, 12> knobs_;
    juce::TooltipWindow tips_ { this };
};

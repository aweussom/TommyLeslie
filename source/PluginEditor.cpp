// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

namespace
{
struct Place
{
    const char *id, *name, *help;
    int group;
};
constexpr const char* kGroups[] { "AMP", "CABINET", "MICROPHONES", "ROTORS", "LEVEL" };
constexpr int kSizes[] { 1, 2, 2, 4, 3 };
constexpr Place kPlaces[] {
    { ids::drive, "Drive", "How hard the valve amplifier is driven. The loudness stays.", 0 },
    { ids::horn, "Horn", "The treble horn against the bass drum.", 1 },
    { ids::direct, "Direct", "How much leaves the cabinet past the rotors. More is a milder effect.", 1 },
    { ids::distance, "Distance", "From the microphones to the rotors: closer gives more movement in pitch.", 2 },
    { ids::width, "Width", "100 % is a microphone on each side, 0 % one for both channels.", 2 },
    { ids::slow, "Slow", "The slow speed against the cabinet's own (40 turns a minute).", 3 },
    { ids::fast, "Fast", "The fast speed against the cabinet's own (423 turns a minute).", 3 },
    { ids::ramp, "Speed Up", "How long the rotors take to a faster speed, against the cabinet's own. The horn is always quicker than the drum.", 3 },
    { ids::rampDown, "Slow Down", "How long the rotors take to a slower speed or to a stop, against the cabinet's own.", 3 },
    { ids::input, "Input", "Level into the amplifier.", 4 },
    { ids::output, "Output", "Level out.", 4 },
    { ids::mix, "Mix", "0 % is the sound as it came in.", 4 },
};
constexpr int kMargin = 16, kTop = 112;
} // namespace

PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), processor_ (p)
{
    setLookAndFeel (&look_);
    const char* names[] { "Slow", "Fast", "Stop" };
    speed_ = std::make_unique<juce::ParameterAttachment> (*p.state.getParameter (ids::speed), [this] (float v) {
        for (int i = 0; i < 3; ++i)
            speeds_[size_t (i)].setToggleState (i == int (std::lround (v)), juce::dontSendNotification);
    });
    for (int i = 0; i < 3; ++i)
    {
        auto& b = speeds_[size_t (i)];
        b.setButtonText (names[i]);
        b.setTooltip ("The rotors' speed. The modulation wheel (CC1) moves it: below 64 slow, from 64 fast.");
        b.setColour (juce::TextButton::buttonOnColourId, tw::colours::accent);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        b.onClick = [this, i] { speed_->setValueAsCompleteGesture (float (i)); };
        addAndMakeVisible (b);
    }
    speed_->sendInitialUpdate();
    amp_.setTooltip ("The valve amplifier of the cabinet on or off.");
    addAndMakeVisible (amp_);
    ampAttachment_ = std::make_unique<State::ButtonAttachment> (p.state, ids::ampOn, amp_);
    for (size_t i = 0; i < knobs_.size(); ++i)
    {
        auto& k = knobs_[i];
        k.slider.setName (kPlaces[i].name);
        k.slider.setTooltip (kPlaces[i].help);
        k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.slider.setColour (juce::Slider::textBoxTextColourId, tw::colours::dim);
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<State::SliderAttachment> (p.state, kPlaces[i].id, k.slider);
        auto* parameter = p.state.getParameter (kPlaces[i].id);
        k.slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
    }
    model_.addItemList ({ "LazyWheel: tight bass", "setBfree: full bass", "Calf: milder" }, 1);
    model_.setTooltip ("Which rotary speaker. The amplifier works with all of them; Direct and Distance do nothing in Calf's.");
    model_.setTitle ("Model");
    addAndMakeVisible (model_);
    model_.onChange = [this] {
        for (size_t i = 0; i < knobs_.size(); ++i)
            if (juce::StringRef (kPlaces[i].id) == juce::StringRef (ids::direct) || juce::StringRef (kPlaces[i].id) == juce::StringRef (ids::distance))
            {
                knobs_[i].slider.setEnabled (model_.getSelectedId() != 3);
                knobs_[i].slider.setAlpha (model_.getSelectedId() != 3 ? 1.0f : 0.35f);
            }
    };
    modelAttachment_ = std::make_unique<State::ComboBoxAttachment> (p.state, ids::model, model_);
    model_.onChange();
    setSize (1020, 270);
}

PluginEditor::~PluginEditor() { setLookAndFeel (nullptr); }

void PluginEditor::resized()
{
    auto top = getLocalBounds().reduced (kMargin, 0).withTrimmedTop (18).removeFromTop (44);
    auto buttons = top.removeFromRight (300);
    for (auto& b : speeds_)
        b.setBounds (buttons.removeFromLeft (100).reduced (3, 4));
    model_.setBounds (top.removeFromRight (220).reduced (6, 4));
    const int cell = (getWidth() - 2 * kMargin) / int (knobs_.size());
    for (int i = 0; i < int (knobs_.size()); ++i)
        knobs_[size_t (i)].slider.setBounds (kMargin + i * cell, kTop + 10, cell, 118);
    amp_.setBounds (kMargin + 10, kTop + 124, cell, 20);
}

void PluginEditor::paint (juce::Graphics& g)
{
    using namespace tw::colours;
    g.fillAll (background);
    g.setColour (text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("TOMMYLESLIE", kMargin, 18, 300, 26, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Rotary speaker: valve amplifier, horn and drum.", kMargin, 44, 460, 18, juce::Justification::centredLeft);
    const int cell = (getWidth() - 2 * kMargin) / int (knobs_.size());
    for (int i = 0, at = kMargin; i < int (std::size (kGroups)); at += kSizes[i++] * cell)
    {
        const juce::Rectangle<int> box (at + 3, kTop - 28, kSizes[i] * cell - 6, getHeight() - kTop + 14);
        g.setColour (panel);
        g.fillRoundedRectangle (box.toFloat(), 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (box.toFloat(), 6.0f, 1.0f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (kGroups[i], box.withHeight (26), juce::Justification::centred);
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (13.5f));
    for (size_t i = 0; i < knobs_.size(); ++i)
    {
        const auto b = knobs_[i].slider.getBounds();
        g.drawText (kPlaces[i].name, b.getX(), b.getY() + tw::knobDiameter (b.getWidth(), b.getHeight()) + tw::kKnobGap, b.getWidth(), tw::kKnobNameHeight, juce::Justification::centred);
    }
}

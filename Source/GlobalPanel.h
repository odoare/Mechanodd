/*
  ==============================================================================

    GlobalPanel.h

    The global settings opened by the top bar's gear button, in a callout:
    the voice count and the portamento time, and the "?" switch for the hover
    help (machine-wide, see AppSettings.h). (The output level and meter are
    at the right end of the tab row.)

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class GlobalPanel : public juce::Component
{
public:
    explicit GlobalPanel (MechanOddAudioProcessor& processor);
    ~GlobalPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredWidth  = 200;
    static constexpr int preferredHeight = 180;

private:
    static constexpr int titleHeight = 26;
    static constexpr int rowHeight   = 26;

    fxme::FxmeLookAndFeel laf;

    fxme::FxmeSlider voices, portamento;
    fxme::AccentToggle tooltipsButton;   // "?": hover help on / off
    fxme::GuiScaleCombo guiScale;        // machine-wide, every open window follows
    juce::Rectangle<int> guiScaleLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlobalPanel)
};

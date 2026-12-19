/*
  ==============================================================================

    GlobalPanel.cpp

  ==============================================================================
*/

#include "GlobalPanel.h"
#include "Theme.h"
#include "Tooltips.h"
#include "AppSettings.h"

namespace tips = mechanodd::tips::global;

GlobalPanel::GlobalPanel (MechanOddAudioProcessor& p)
    : voices     (p.apvts, MechanOddAudioProcessor::numVoicesId,  "Voices", MechanOddTheme::modulation),
      portamento (p.apvts, MechanOddAudioProcessor::portamentoId, "Porta",  MechanOddTheme::modulation),
      guiScale   (mechanodd::appProperties())
{
    laf.setAccentColour (MechanOddTheme::modulation);

    for (auto* k : { &voices, &portamento })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setShowLabel (true);          // name drawn below the knob by FxmeLookAndFeel
        k->setLookAndFeel (&laf);
        MechanOddTheme::accentSlider (*k, MechanOddTheme::modulation);
        addAndMakeVisible (*k);
    }
    voices.setTooltip (tips::voices);
    portamento.setTooltip (tips::portamento);

    tooltipsButton.setButtonText ("?");
    tooltipsButton.setAccent (MechanOddTheme::modulation);
    tooltipsButton.setTooltip (tips::tooltips);
    tooltipsButton.setToggleState (mechanodd::getUiTooltips(), juce::dontSendNotification);
    tooltipsButton.onClick = [this] { mechanodd::setUiTooltips (tooltipsButton.getToggleState()); };
    addAndMakeVisible (tooltipsButton);

    guiScale.setTooltip (tips::guiScale);
    guiScale.setLookAndFeel (&laf);
    MechanOddTheme::accentComboBox (guiScale, MechanOddTheme::modulation);
    addAndMakeVisible (guiScale);

    setSize (preferredWidth, preferredHeight);
}

GlobalPanel::~GlobalPanel()
{
    for (auto* k : { &voices, &portamento })
        k->setLookAndFeel (nullptr);
    guiScale.setLookAndFeel (nullptr);
}

void GlobalPanel::paint (juce::Graphics& g)
{
    MechanOddTheme::paintBackground (g, getLocalBounds().toFloat());

    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    g.drawText ("Global", getLocalBounds().reduced (10, 0).removeFromTop (titleHeight + 4),
                juce::Justification::centredLeft);

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("GUI size", guiScaleLabel, juce::Justification::centredLeft);
}

void GlobalPanel::resized()
{
    auto area = getLocalBounds().reduced (8);
    auto title = area.removeFromTop (titleHeight);
    tooltipsButton.setBounds (title.removeFromRight (titleHeight).reduced (2));
    area.removeFromTop (4);
    auto scaleRow = area.removeFromBottom (rowHeight);
    guiScale.setBounds (scaleRow.removeFromRight (scaleRow.getWidth() / 2).reduced (2, 2));
    guiScaleLabel = scaleRow.withTrimmedLeft (2);
    const int knobW = area.getWidth() / 2;
    voices.setBounds     (area.removeFromLeft (knobW).reduced (2));
    portamento.setBounds (area.reduced (2));
}

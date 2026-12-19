/*
  ==============================================================================

    PluginEditor.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "SourceSlotComponent.h"
#include "ResonatorSlotComponent.h"
#include "FeedbackMatrixComponent.h"
#include "EffectsTabComponent.h"
#include "ModulationComponent.h"
#include "GlobalPanel.h"
#include "OutputMeter.h"
#include "Theme.h"
#include "MechanOddVersion.h"   // generated: MECHANODD_VERSION_DISPLAY
#include "AppSettings.h"

// TabbedComponent that paints the shared StrinGO gradient behind every tab
// instead of the default per-tab background fill.
class GradientTabbedComponent : public juce::TabbedComponent
{
public:
    GradientTabbedComponent() : juce::TabbedComponent (juce::TabbedButtonBar::TabsAtTop) {}
    void paint (juce::Graphics& g) override { MechanOddTheme::paintBackground (g, getLocalBounds().toFloat()); }
};

class MechanOddAudioProcessorEditor  : public fxme::ScalableEditor   // the GUI size of the gear's panel
{
public:
    MechanOddAudioProcessorEditor (MechanOddAudioProcessor&);
    ~MechanOddAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** Opens the voice count and portamento in a callout under the gear. */
    void showGlobalPanel();

    /** An image from the binary data (e.g. "logo686_png"); invalid if absent. */
    static juce::Image assetImage (const char* resourceName);

    MechanOddAudioProcessor& audioProcessor;

    // For the editor's own controls (the output fader) and the tooltips; set
    // on those directly, not on the editor, so the tabs' components keep
    // their own (each tinted with its section's accent).
    fxme::FxmeLookAndFeel laf;

    // The top bar: the FX-Mechanics logo, name, tagline, the plugin's icon,
    // then the global presets ("..." opens the browser), the gear for the
    // global settings, the help, the version and the fx-mechanics.com link.
    // (The output level and meter are at the right end of the tab row.)
    fxme::TopBar topBar { MechanOddTheme::displayName, MechanOddTheme::tagline,
                          MECHANODD_VERSION_DISPLAY, assetImage ("logo686_png") };
    fxme::PresetBarComponent presetBar { audioProcessor.getPresetManager() };
    fxme::GearButton globalButton;
    fxme::InfoButton infoButton;

    GradientTabbedComponent tabs;

    // The output level and meter, on every tab: over the right end of the
    // tab row (declared after the tabs, so in front of them).
    fxme::FxmeSlider outputSlider;
    OutputMeter outputMeter { audioProcessor };

    std::unique_ptr<juce::Component> sourcesTab;
    std::vector<std::unique_ptr<SourceSlotComponent>> sourceSlots;

    std::unique_ptr<juce::Component> resonatorsTab;
    std::vector<std::unique_ptr<ResonatorSlotComponent>> resonatorSlots;

    std::unique_ptr<FeedbackMatrixComponent> matrixComponent;

    std::unique_ptr<EffectsTabComponent> effectsTabComponent;

    std::unique_ptr<ModulationComponent> modulationComponent;

    // The hover help, with an off switch (the "?" in the gear's callout,
    // saved machine-wide in AppSettings). Asking per tip rather than
    // destroying the window: one object, and the switch covers every
    // component under the editor, callouts included. Declared after the
    // other children; it keeps itself on top anyway.
    struct ToggleableTooltipWindow : public juce::TooltipWindow
    {
        using juce::TooltipWindow::TooltipWindow;
        juce::String getTipFor (juce::Component& c) override
        {
            return mechanodd::getUiTooltips() ? juce::TooltipWindow::getTipFor (c) : juce::String();
        }
    };
    ToggleableTooltipWindow tooltipWindow { this, 700 };

    // Typing in the preset browsers' name fields (and in the knobs' value
    // entry) in a hosted window. Exactly one, declared after the children.
    fxme::TextEntryFocusFixer textEntryFixer { *this };

    // The about box: 1.5 s once per plugin instance, and until clicked from the
    // top bar's logo or icon. The last child, so it covers everything.
    fxme::SplashOverlay splash;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MechanOddAudioProcessorEditor)
};

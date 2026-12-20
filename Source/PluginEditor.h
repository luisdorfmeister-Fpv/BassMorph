#pragma once
#include "PluginProcessor.h"
#include "NeonUI.h"

//==============================================================================
// Zeile aus Buttons für einen Auswahl-Parameter (Radio-Verhalten)
class ChoiceRow : public juce::Component
{
public:
    ChoiceRow (juce::RangedAudioParameter& p, const juce::StringArray& labels, juce::Colour accent = Neon::cyan)
        : att (p, [this] (float v) { setSel ((int) std::round (v)); })
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = buttons.add (new NeonButton (labels[i], accent));
            b->setClickingTogglesState (false);
            b->onClick = [this, i] { att.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        att.sendInitialUpdate();
    }

    void resized() override
    {
        const int n = buttons.size();
        if (n == 0) return;
        const float w = (float) getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
            buttons[i]->setBounds (juce::Rectangle<float> (w * (float) i, 0.f, w, (float) getHeight()).reduced (1.f).toNearestInt());
    }

private:
    void setSel (int s)
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == s, juce::dontSendNotification);
    }
    juce::OwnedArray<NeonButton> buttons;
    juce::ParameterAttachment att;
};

//==============================================================================
class BassMorphEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BassMorphEditor (BassMorphProcessor&);
    ~BassMorphEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Scope;   // Modulationsverlauf
    struct WtView;  // Wavetable-Ansicht
    struct FiltView; // Filterkurve
    struct NoteBox; // Notenanzeige

    void timerCallback() override;
    void refreshMode();
    void setPreset (int i);
    void loadWavetable();
    NeonKnob& knob (const char* id, const juce::String& label, bool bipolar = false);
    NeonKnob keyKnob;
    juce::Label keyLabel;

    BassMorphProcessor& proc;
    NeonLookAndFeel laf;

    struct KnobItem { std::unique_ptr<NeonKnob> k; std::unique_ptr<juce::Label> l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::map<juce::String, KnobItem> knobs;

    std::unique_ptr<Scope> scope;
    std::unique_ptr<WtView> wtView;
    std::unique_ptr<FiltView> filtView;
    std::unique_ptr<NoteBox> noteBox;
    std::unique_ptr<ChoiceRow> rowMode, rowSrc, rowType, rowSlope, rowShape, rowOct;
    NeonButton btnWt { "ON" }, btnFilt { "ON" }, btnSub { "ON" }, btnFin { "ON" }, btnMidi { "MIDI" }, btnLoad { "LOAD" },
               btnPrev { "<" }, btnNext { ">" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aWt, aFilt, aSub, aFin, aMidi;
    juce::ComboBox presetBox, wtBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> aWtBox;
    std::unique_ptr<juce::FileChooser> chooser;
    bool classic = false;
    juce::Rectangle<int> panelEnv, panelWt, panelFilt, secInput, secOsc, secSub, secFx, secFin, classicArea;
    bool clipOn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassMorphEditor)
};

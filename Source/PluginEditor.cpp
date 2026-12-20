#include "PluginEditor.h"
#include <set>
#include <map>
#include <complex>

using namespace juce;

namespace
{
    String noteName (int n)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return String (names[((n % 12) + 12) % 12]) + String (n / 12 - 1);
    }

    void drawPanel (Graphics& g, Rectangle<int> r, const String& title, bool darkPanel)
    {
        auto f = r.toFloat();
        g.setColour (darkPanel ? Neon::panel : Neon::section);
        g.fillRoundedRectangle (f, 10.f);
        g.setColour (darkPanel ? Neon::line : Colour (0xff3d6a91));
        g.drawRoundedRectangle (f.reduced (0.5f), 10.f, 1.f);
        g.setFont (Neon::font (12.f, true));
        g.setColour (darkPanel ? Neon::text : Neon::navy);
        g.drawText (title, f.getX() + 14.f, f.getY() + 6.f, 140.f, 20.f, Justification::centredLeft);
    }
}

//==============================================================================
struct BassMorphEditor::Scope : public Component
{
    explicit Scope (BassMorphProcessor& p) : proc (p) { hist.assign (200, 0.f); }
    void push() { hist[(size_t) pos] = proc.dispMod.load(); pos = (pos + 1) % (int) hist.size(); repaint(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Neon::dark); g.fillRoundedRectangle (r, 7.f);
        g.setColour (Neon::line.withAlpha (0.5f));
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (r.getHeight() * (float) i / 4.f), 4.f, r.getRight() - 4.f);
        Path p;
        const int n = (int) hist.size();
        for (int i = 0; i < n; ++i)
        {
            const float v = hist[(size_t) ((pos + i) % n)];
            const float x = r.getX() + 4.f + (r.getWidth() - 8.f) * (float) i / (float) (n - 1);
            const float y = r.getBottom() - 6.f - v * (r.getHeight() - 14.f);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        Path fill (p);
        fill.lineTo (r.getRight() - 4.f, r.getBottom() - 6.f);
        fill.lineTo (r.getX() + 4.f, r.getBottom() - 6.f);
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (Neon::cyan.withAlpha (0.35f), 0.f, r.getY(), Neon::violet.withAlpha (0.03f), 0.f, r.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Colours::white.withAlpha (0.9f));
        g.strokePath (p, PathStrokeType (2.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
        g.drawText (proc.apvts.getRawParameterValue (ID::envSrc)->load() > 0.5f ? "LFO" : "ENVELOPE FOLLOWER", r.reduced (8.f, 5.f), Justification::topLeft);
    }
    BassMorphProcessor& proc;
    std::vector<float> hist;
    int pos = 0;
};

struct BassMorphEditor::WtView : public Component
{
    explicit WtView (BassMorphProcessor& p) : proc (p) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Neon::dark); g.fillRoundedRectangle (r, 7.f);
        auto wt = proc.getDisplayWavetable();
        if (wt == nullptr) return;
        const float lo = proc.apvts.getRawParameterValue (ID::posLo)->load();
        const float hi = jmax (lo, proc.apvts.getRawParameterValue (ID::posHi)->load());
        const float cur = lo + (hi - lo) * proc.dispMod.load();
        constexpr int rows = 26, np = 160;
        float buf[np];
        auto area = r.reduced (10.f, 8.f);
        const float amp = area.getHeight() * 0.28f, skew = area.getHeight() * 0.42f, xs = area.getWidth() * 0.82f;
        for (int i = 0; i < rows; ++i)
        {
            const float pos = (float) i / (float) (rows - 1);
            wt->displayFrame (pos, buf, np);
            const float oy = area.getBottom() - amp * 0.9f - skew * pos;
            const float ox = area.getX() + area.getWidth() * 0.18f * pos;
            Path p;
            for (int k = 0; k < np; ++k)
            {
                const float x = ox + xs * (float) k / (float) (np - 1);
                const float y = oy - buf[k] * amp;
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            const bool inRange = pos >= lo - 0.02f && pos <= hi + 0.02f;
            g.setColour (inRange ? Neon::cyan.withAlpha (0.55f) : Neon::dim.withAlpha (0.28f));
            g.strokePath (p, PathStrokeType (1.f));
        }
        // aktuelle Position
        wt->displayFrame (cur, buf, np);
        const float oy = area.getBottom() - amp * 0.9f - skew * cur;
        const float ox = area.getX() + area.getWidth() * 0.18f * cur;
        Path p;
        for (int k = 0; k < np; ++k)
        {
            const float x = ox + xs * (float) k / (float) (np - 1), y = oy - buf[k] * amp;
            if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (Neon::violet.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (5.f));
        g.setColour (Colours::white); g.strokePath (p, PathStrokeType (2.f));
        g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
        g.drawText ((proc.isCustomWavetable() ? "CUSTOM: " : "") + wt->name, r.reduced (8.f, 5.f), Justification::topLeft);
    }
    BassMorphProcessor& proc;
};

struct BassMorphEditor::FiltView : public Component
{
    explicit FiltView (BassMorphProcessor& p) : proc (p) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Neon::dark); g.fillRoundedRectangle (r, 7.f);
        auto area = r.reduced (8.f, 10.f);
        auto fx = [&] (float hz) { return area.getX() + area.getWidth() * std::log (hz / 20.f) / std::log (1000.f); };
        auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        g.setColour (Neon::line.withAlpha (0.6f));
        for (float f : { 100.f, 1000.f, 10000.f }) g.drawVerticalLine ((int) fx (f), area.getY(), area.getBottom());
        const float lo = P (ID::cutLo), hi = jmax (lo, P (ID::cutHi));
        g.setColour (Neon::violet.withAlpha (0.16f));
        g.fillRect (Rectangle<float> (fx (lo), area.getY(), fx (hi) - fx (lo), area.getHeight()));

        const float cut = jlimit (lo, hi, proc.dispCut.load() > 0.f ? proc.dispCut.load() : lo);
        const float k = jmax (0.06f, 2.f - 1.94f * P (ID::res));
        const int type = (int) P (ID::filtType);
        const int order = P (ID::filtSlope) > 0.5f ? 2 : 1;
        const bool on = P (ID::filtOn) > 0.5f;
        Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const float hz = 20.f * std::pow (1000.f, (float) i / 200.f);
            const float x = hz / cut;
            std::complex<float> den (1.f - x * x, k * x), h;
            if (type == 0) h = 1.f / den;
            else if (type == 1) h = std::complex<float> (0.f, k * x) / den;
            else h = std::complex<float> (x * x, 0.f) / den;
            float m = std::abs (h);
            if (order == 2) m *= m;
            const float db = on ? jlimit (-30.f, 20.f, 20.f * std::log10 (jmax (1e-4f, m))) : 0.f;
            const float y = area.getY() + area.getHeight() * (1.f - (db + 30.f) / 50.f);
            const float xx = area.getX() + area.getWidth() * (float) i / 200.f;
            if (i == 0) p.startNewSubPath (xx, y); else p.lineTo (xx, y);
        }
        g.setColour (Colours::white.withAlpha (0.92f));
        g.strokePath (p, PathStrokeType (2.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Neon::cyan);
        g.fillEllipse (fx (cut) - 4.f, area.getY() + area.getHeight() * (1.f - 30.f / 50.f) - 4.f, 8.f, 8.f);
        g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
        g.drawText (String ((int) cut) + " Hz", r.reduced (8.f, 5.f), Justification::topLeft);
    }
    BassMorphProcessor& proc;
};

struct BassMorphEditor::NoteBox : public Component
{
    explicit NoteBox (BassMorphProcessor& p) : proc (p) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Neon::dark); g.fillRoundedRectangle (r, 8.f);
        g.setColour (Neon::line); g.drawRoundedRectangle (r.reduced (0.5f), 8.f, 1.f);
        const int n = proc.effectiveNote();
        const bool midi = proc.apvts.getRawParameterValue (ID::midiOn)->load() > 0.5f;
        g.setColour (Neon::cyan);
        g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), jmin (46.f, r.getHeight() * 0.62f), Font::bold)));
        g.drawText (noteName (n), r.reduced (34.f, 0.f).withTrimmedBottom (12.f), Justification::centred);
        g.setColour (Neon::dim); g.setFont (Neon::font (11.f, true));
        const float hz = 440.f * std::pow (2.f, ((float) n - 69.f) / 12.f);
        g.drawText (String (hz, 2) + " Hz" + (midi ? "   MIDI" : "   LOCKED"), r.withTrimmedTop (r.getHeight() - 20.f), Justification::centred);
        g.setColour (Neon::cyan.withAlpha (0.8f)); g.setFont (Neon::font (22.f, true));
        g.drawText ("<", r.withWidth (30.f), Justification::centred);
        g.drawText (">", r.withTrimmedLeft (r.getWidth() - 30.f), Justification::centred);
    }
    void step (int d)
    {
        if (auto* p = proc.apvts.getParameter (ID::note))
        {
            const int v = jlimit (12, 72, (int) proc.apvts.getRawParameterValue (ID::note)->load() + d);
            p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
        }
        repaint();
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.x < 40) step (-1); else if (e.x > getWidth() - 40) step (1);
    }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { step (w.deltaY > 0 ? 1 : -1); }
    BassMorphProcessor& proc;
};

//==============================================================================
NeonKnob& BassMorphEditor::knob (const char* id, const String& label, bool bipolar)
{
    auto& it = knobs[id];
    it.k = std::make_unique<NeonKnob>();
    it.l = std::make_unique<Label> ("", label);
    it.l->setJustificationType (Justification::centred);
    it.l->setFont (Neon::font (10.f, true));
    {
        static const std::set<String> top { ID::envAmt, ID::denoise, ID::lfoRate, ID::envAtk, ID::envRel, ID::posLo, ID::posHi,
                                            ID::cutLo, ID::cutHi, ID::res, ID::fDrive, ID::fMix };
        it.l->setColour (Label::textColourId, top.count (id) ? Neon::dim : Neon::navy);
    }
    it.l->setInterceptsMouseClicks (false, false);
    if (bipolar) it.k->getProperties().set ("bipolar", true);
    addAndMakeVisible (*it.k);
    addAndMakeVisible (*it.l);
    it.a = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *it.k);
    {
        auto* rp = proc.apvts.getParameter (id);
        it.k->textFromValueFunction = [rp] (double v)
        {
            const float n = rp->convertTo0to1 ((float) v);
            auto t = rp->getText (n, 8);
            const auto lab = rp->getLabel();
            if (t.containsChar ('.'))
            {
                const double a = std::abs (v);
                t = String (v, a >= 1000.0 ? 0 : (a >= 100.0 ? 0 : (a >= 10.0 ? 1 : 2)));
            }
            return t + lab;
        };
        it.k->valueFromTextFunction = [rp] (const String& t) { return (double) rp->convertFrom0to1 (rp->getValueForText (t)); };
        it.k->updateText();
    }
    it.k->setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    return *it.k;
}

BassMorphEditor::BassMorphEditor (BassMorphProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);

    scope = std::make_unique<Scope> (p);
    wtView = std::make_unique<WtView> (p);
    filtView = std::make_unique<FiltView> (p);
    noteBox = std::make_unique<NoteBox> (p);
    addAndMakeVisible (*scope); addAndMakeVisible (*wtView); addAndMakeVisible (*filtView); addAndMakeVisible (*noteBox);

    auto param = [&] (const char* id) -> RangedAudioParameter& { return *p.apvts.getParameter (id); };
    rowMode  = std::make_unique<ChoiceRow> (param (ID::mode), StringArray { "CLASSIC", "ADVANCED" }, Neon::violet);
    rowSrc   = std::make_unique<ChoiceRow> (param (ID::envSrc), StringArray { "ENV", "LFO" });
    rowType  = std::make_unique<ChoiceRow> (param (ID::filtType), StringArray { "LP", "BP", "HP" });
    rowSlope = std::make_unique<ChoiceRow> (param (ID::filtSlope), StringArray { "12", "24" });
    rowShape = std::make_unique<ChoiceRow> (param (ID::subShape), StringArray { "SIN", "TRI", "SAW", "SQR" });
    rowOct   = std::make_unique<ChoiceRow> (param (ID::octave), StringArray { "-12", "0", "+12" });
    for (auto* c : { rowMode.get(), rowSrc.get(), rowType.get(), rowSlope.get(), rowShape.get(), rowOct.get() })
        addAndMakeVisible (*c);

    for (auto* b : { &btnWt, &btnFilt, &btnSub, &btnFin, &btnMidi })
    { b->setClickingTogglesState (true); addAndMakeVisible (*b); }
    aWt   = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::wtOn, btnWt);
    aFilt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::filtOn, btnFilt);
    aSub  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::subOn, btnSub);
    aFin  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::finOn, btnFin);
    aMidi = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ID::midiOn, btnMidi);

    addAndMakeVisible (btnLoad); addAndMakeVisible (btnPrev); addAndMakeVisible (btnNext);
    btnLoad.onClick = [this] { loadWavetable(); };
    btnPrev.onClick = [this] { setPreset ((presetBox.getSelectedId() - 2 + BassMorphProcessor::numPresets()) % BassMorphProcessor::numPresets()); };
    btnNext.onClick = [this] { setPreset (presetBox.getSelectedId() % BassMorphProcessor::numPresets()); };

    for (int i = 0; i < BassMorphProcessor::numPresets(); ++i) presetBox.addItem (BassMorphProcessor::presetName (i), i + 1);
    presetBox.setSelectedId ((int) p.apvts.getRawParameterValue (ID::preset)->load() + 1, dontSendNotification);
    presetBox.onChange = [this] { setPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    for (int i = 0; i < Wavetable::numBuiltins(); ++i) wtBox.addItem (Wavetable::builtinName (i), i + 1);
    addAndMakeVisible (wtBox);
    aWtBox = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ID::wtIdx, wtBox);

    keyKnob.setRange (0.0, 11.0, 1.0);
    keyKnob.setValue (p.effectiveNote() % 12, dontSendNotification);
    keyKnob.textFromValueFunction = [] (double v) { static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return String (n[jlimit (0, 11, (int) std::round (v))]); };
    keyKnob.valueFromTextFunction = [] (const String& t) { static const StringArray n { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return (double) jmax (0, n.indexOf (t.trim().toUpperCase())); };
    keyKnob.updateText();
    keyKnob.onValueChange = [this]
    {
        auto* np = proc.apvts.getParameter (ID::note);
        const int cur = (int) proc.apvts.getRawParameterValue (ID::note)->load();
        const int nn = jlimit (12, 72, (cur / 12) * 12 + (int) std::round (keyKnob.getValue()));
        if (nn != cur) np->setValueNotifyingHost (np->convertTo0to1 ((float) nn));
    };
    addAndMakeVisible (keyKnob);
    keyLabel.setText ("KEY", dontSendNotification);
    keyLabel.setJustificationType (Justification::centred);
    keyLabel.setFont (Neon::font (10.f, true));
    keyLabel.setColour (Label::textColourId, Neon::navy);
    keyLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (keyLabel);

    knob (ID::classicAmt, "AMOUNT");
    knob (ID::inGain, "INPUT GAIN", true); knob (ID::outGain, "OUTPUT", true);
    knob (ID::envAmt, "AMOUNT"); knob (ID::denoise, "DENOISE"); knob (ID::lfoRate, "RATE");
    knob (ID::envAtk, "FOLLOW ATK"); knob (ID::envRel, "FOLLOW REL");
    knob (ID::posLo, "POS LOW"); knob (ID::posHi, "POS HIGH");
    knob (ID::cutLo, "CUT LOW"); knob (ID::cutHi, "CUT HIGH"); knob (ID::res, "RESO");
    knob (ID::fDrive, "DRIVE"); knob (ID::fMix, "MIX");
    knob (ID::oscLevel, "LEVEL"); knob (ID::pitch, "PITCH", true);
    knob (ID::vcaAtk, "ATTACK"); knob (ID::vcaRel, "RELEASE");
    knob (ID::subLevel, "LEVEL"); knob (ID::subDrive, "DRIVE");
    knob (ID::noise, "NOISE"); knob (ID::width, "WIDTH"); knob (ID::reverb, "REVERB");
    knob (ID::eqLo, "LOW", true); knob (ID::eqMid, "MID", true); knob (ID::eqHi, "HIGH", true);
    knob (ID::finAmt, "AMOUNT"); knob (ID::finTime, "TIME"); knob (ID::mix, "MIX");

    refreshMode();
    startTimerHz (30);
}

BassMorphEditor::~BassMorphEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BassMorphEditor::setPreset (int i)
{
    proc.applyPreset (i);
    presetBox.setSelectedId (i + 1, dontSendNotification);
}

void BassMorphEditor::loadWavetable()
{
    chooser = std::make_unique<FileChooser> ("Wavetable laden (.wav)", File(), "*.wav;*.WAV");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == File()) return;
        const String err = proc.loadCustomWavetable (f);
        if (err.isNotEmpty())
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Wavetable", err);
        repaint();
    });
}

void BassMorphEditor::timerCallback()
{
    scope->push();
    wtView->repaint();
    filtView->repaint();
    noteBox->repaint();
    if (! keyKnob.isMouseButtonDown())
        keyKnob.setValue (proc.apvts.getRawParameterValue (ID::note)->load() - 12.f * std::floor (proc.apvts.getRawParameterValue (ID::note)->load() / 12.f), dontSendNotification);
    const bool nowClip = proc.dispClip.load();
    const int wantMode = proc.apvts.getRawParameterValue (ID::mode)->load() < 0.5f;
    if ((bool) wantMode != classic) refreshMode();
    if (nowClip != clipOn) { clipOn = nowClip; repaint (getWidth() - 110, 0, 110, 48); }
}

void BassMorphEditor::refreshMode()
{
    classic = proc.apvts.getRawParameterValue (ID::mode)->load() < 0.5f;
    const std::set<String> classicKnobs { ID::classicAmt, ID::inGain, ID::outGain, ID::mix };
    for (auto& kv : knobs)
    {
        const bool show = classic ? classicKnobs.count (kv.first) > 0 : kv.first != String (ID::classicAmt);
        kv.second.k->setVisible (show);
        kv.second.l->setVisible (show);
    }
    for (auto* c : std::initializer_list<Component*> { scope.get(), wtView.get(), filtView.get(), rowSrc.get(), rowType.get(), rowSlope.get(),
                                                       rowShape.get(), rowOct.get(), &btnWt, &btnFilt, &btnSub, &btnFin, &btnLoad })
        c->setVisible (! classic);
    btnMidi.setVisible (true);
    keyKnob.setVisible (classic);
    keyLabel.setVisible (classic);
    rowOct->setVisible (classic || ! classic);
    noteBox->setVisible (true);
    wtBox.setVisible (true);
    setSize (classic ? 460 : 1000, classic ? 560 : 610);
    resized();
    repaint();
}

//==============================================================================
void BassMorphEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff6fa3cf), 0.f, 0.f, Colour (0xff4d7da7), 0.f, (float) getHeight(), false));
    g.fillAll();

    // Kopfzeile
    g.setColour (Neon::panel);
    g.fillRect (0, 0, getWidth(), 48);
    g.setColour (Neon::line); g.drawHorizontalLine (48, 0.f, (float) getWidth());
    g.setFont (Neon::font (22.f, true));
    g.setColour (Colours::white);
    g.drawText ("BASSMORPH", 16, 0, 200, 48, Justification::centredLeft);
    g.setColour (Neon::dim); g.setFont (Neon::font (10.f, true));
    g.drawText ("SOUND IN, BASS OUT", 16, 31, 200, 14, Justification::centredLeft);

    // Pegel + Clip
    const float inL = jlimit (0.f, 1.f, proc.dispIn.load()), outL = jlimit (0.f, 1.f, proc.dispOut.load());
    const int mx = getWidth() - 100;
    g.setColour (Neon::panel2); g.fillRoundedRectangle ((float) mx, 14.f, 50.f, 6.f, 3.f); g.fillRoundedRectangle ((float) mx, 26.f, 50.f, 6.f, 3.f);
    g.setColour (Neon::cyan); g.fillRoundedRectangle ((float) mx, 14.f, 50.f * inL, 6.f, 3.f);
    g.setColour (Neon::violet); g.fillRoundedRectangle ((float) mx, 26.f, 50.f * outL, 6.f, 3.f);
    g.setColour (clipOn ? Neon::danger : Neon::panel2); g.fillEllipse ((float) mx + 62.f, 16.f, 12.f, 12.f);
    g.setColour (Neon::dim); g.setFont (Neon::font (9.f, true)); g.drawText ("CLIP", mx + 56, 30, 28, 12, Justification::centred);

    if (classic)
    {
        g.setColour (Neon::navy); g.setFont (Neon::font (11.f, true));
        g.drawText ("WAVE", 20, 448, 100, 16, Justification::centredLeft);
        return;
    }

    drawPanel (g, panelEnv, "ENVELOPE", true);
    drawPanel (g, panelWt, "WAVETABLE", true);
    drawPanel (g, panelFilt, "FILTER", true);
    drawPanel (g, secInput, "INPUT", false);
    drawPanel (g, secOsc, "OSCILLATOR", false);
    drawPanel (g, secSub, "SUB", false);
    drawPanel (g, secFx, "FX", false);
    drawPanel (g, secFin, "FINISH", false);
}

void BassMorphEditor::resized()
{
    auto put = [this] (const char* id, int cx, int y, int size)
    {
        auto it = knobs.find (id);
        if (it == knobs.end()) return;
        it->second.k->setBounds (cx - size / 2 - 8, y, size + 16, size + 18);
        it->second.l->setBounds (cx - 40, y + size + 18, 80, 14);
    };

    // Kopfzeile
    const int cx = classic ? getWidth() / 2 : 480;
    const int pw = classic ? 190 : 220;
    const int py = classic ? 58 : 12;
    if (classic)
    {
        rowMode->setBounds (170, 12, 150, 24);
        btnPrev.setBounds (cx - pw / 2 - 34, py, 28, 26);
        presetBox.setBounds (cx - pw / 2, py, pw, 26);
        btnNext.setBounds (cx + pw / 2 + 6, py, 28, 26);
        put (ID::classicAmt, getWidth() / 2, 100, 230);
        put (ID::inGain, 70, 150, 56);
        put (ID::outGain, getWidth() - 70, 150, 56);
        put (ID::mix, getWidth() - 70, 270, 56);
        keyKnob.setBounds (70 - 36, 270, 72, 90);
        keyLabel.setBounds (70 - 40, 270 + 74 + 18, 80, 14);
        rowOct->setBounds (20, 410, 110, 24);
        noteBox->setBounds (getWidth() / 2 - 95, 400, 190, 80);
        wtBox.setBounds (20, 468, 120, 26);
        btnMidi.setBounds (getWidth() / 2 - 60, 492, 120, 28);
        return;
    }

    rowMode->setBounds (getWidth() - 340, 12, 150, 24);
    btnPrev.setBounds (cx - pw / 2 - 34, py, 28, 26);
    presetBox.setBounds (cx - pw / 2, py, pw, 26);
    btnNext.setBounds (cx + pw / 2 + 6, py, 28, 26);

    const int m = 16, gap = 12, top = 58;
    const int pwid = (getWidth() - 2 * m - 2 * gap) / 3, ph = 262;
    panelEnv  = { m, top, pwid, ph };
    panelWt   = { m + pwid + gap, top, pwid, ph };
    panelFilt = { m + 2 * (pwid + gap), top, pwid, ph };

    auto dispRect = [] (Rectangle<int> p) { return Rectangle<int> (p.getX() + 10, p.getY() + 32, p.getWidth() - 20, 120); };
    scope->setBounds (dispRect (panelEnv));
    wtView->setBounds (dispRect (panelWt));
    filtView->setBounds (dispRect (panelFilt));

    rowSrc->setBounds (panelEnv.getRight() - 90, panelEnv.getY() + 5, 80, 22);
    {
        const int ky = panelEnv.getY() + 162, sp = pwid / 5;
        put (ID::envAmt, panelEnv.getX() + sp / 2, ky, 42);
        put (ID::denoise, panelEnv.getX() + sp * 3 / 2, ky, 42);
        put (ID::lfoRate, panelEnv.getX() + sp * 5 / 2, ky, 42);
        put (ID::envAtk, panelEnv.getX() + sp * 7 / 2, ky, 42);
        put (ID::envRel, panelEnv.getX() + sp * 9 / 2, ky, 42);
    }
    btnWt.setBounds (panelWt.getX() + 98, panelWt.getY() + 5, 40, 22);
    wtBox.setBounds (panelWt.getX() + 144, panelWt.getY() + 4, pwid - 144 - 66, 24);
    btnLoad.setBounds (panelWt.getRight() - 58, panelWt.getY() + 5, 48, 22);
    put (ID::posLo, panelWt.getX() + pwid / 3, panelWt.getY() + 162, 46);
    put (ID::posHi, panelWt.getX() + pwid * 2 / 3, panelWt.getY() + 162, 46);

    btnFilt.setBounds (panelFilt.getX() + 78, panelFilt.getY() + 5, 40, 22);
    rowType->setBounds (panelFilt.getX() + 128, panelFilt.getY() + 5, 100, 22);
    rowSlope->setBounds (panelFilt.getX() + 234, panelFilt.getY() + 5, 70, 22);
    {
        const int ky = panelFilt.getY() + 162, sp = pwid / 5;
        put (ID::cutLo, panelFilt.getX() + sp / 2, ky, 42);
        put (ID::cutHi, panelFilt.getX() + sp * 3 / 2, ky, 42);
        put (ID::res, panelFilt.getX() + sp * 5 / 2, ky, 42);
        put (ID::fDrive, panelFilt.getX() + sp * 7 / 2, ky, 42);
        put (ID::fMix, panelFilt.getX() + sp * 9 / 2, ky, 42);
    }

    const int by = top + ph + gap, bh = getHeight() - by - m;
    int x = m;
    secInput = { x, by, 130, bh }; x += 130 + gap;
    secOsc   = { x, by, 270, bh }; x += 270 + gap;
    secSub   = { x, by, 160, bh }; x += 160 + gap;
    secFx    = { x, by, 236, bh }; x += 236 + gap;
    secFin   = { x, by, getWidth() - m - x, bh };

    put (ID::inGain, secInput.getCentreX(), by + 36, 70);
    put (ID::vcaAtk, secInput.getX() + 35, by + 154, 36);
    put (ID::vcaRel, secInput.getX() + 95, by + 154, 36);

    noteBox->setBounds (secOsc.getX() + 12, by + 32, secOsc.getWidth() - 24, 78);
    btnMidi.setBounds (secOsc.getX() + 12, by + 118, 60, 24);
    rowOct->setBounds (secOsc.getX() + 82, by + 118, secOsc.getWidth() - 94, 24);
    put (ID::oscLevel, secOsc.getX() + 80, by + 150, 44);
    put (ID::pitch, secOsc.getRight() - 80, by + 150, 44);

    btnSub.setBounds (secSub.getX() + 60, by + 5, 40, 22);
    put (ID::subLevel, secSub.getCentreX(), by + 36, 70);
    rowShape->setBounds (secSub.getX() + 8, by + 140, secSub.getWidth() - 16, 22);
    put (ID::subDrive, secSub.getCentreX(), by + 172, 36);

    put (ID::eqLo, secFx.getX() + 40, by + 34, 44);
    put (ID::eqMid, secFx.getCentreX(), by + 34, 44);
    put (ID::eqHi, secFx.getRight() - 40, by + 34, 44);
    put (ID::noise, secFx.getX() + 40, by + 134, 44);
    put (ID::width, secFx.getCentreX(), by + 134, 44);
    put (ID::reverb, secFx.getRight() - 40, by + 134, 44);

    btnFin.setBounds (secFin.getX() + 62, by + 5, 40, 22);
    put (ID::finAmt, secFin.getCentreX(), by + 36, 70);
    const int fw = secFin.getWidth() / 3;
    put (ID::finTime, secFin.getX() + fw / 2, by + 154, 34);
    put (ID::mix, secFin.getX() + fw * 3 / 2, by + 154, 34);
    put (ID::outGain, secFin.getX() + fw * 5 / 2, by + 154, 34);
}

#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float pi = MathConstants<float>::pi;
    inline float mtof (float m) { return 440.f * std::pow (2.f, (m - 69.f) / 12.f); }
    inline float smoothstep (float a, float b, float x)
    {
        const float t = jlimit (0.f, 1.f, (x - a) / (b - a));
        return t * t * (3.f - 2.f * t);
    }
    inline float coef (float ms, double sr) { return 1.f - std::exp (-1.f / (jmax (0.01f, ms) * 0.001f * (float) sr)); }

    const StringArray kSrc { "ENV", "LFO" }, kType { "LP", "BP", "HP" }, kSlope { "12", "24" },
                      kShape { "SIN", "TRI", "SAW", "SQR" }, kOct { "-12", "0", "+12" }, kMode { "CLASSIC", "ADVANCED" };

    struct PresetDef { const char* name; std::vector<std::pair<const char*, float>> v; };

    // wtIdx: 0 Saw, 1 Square, 2 Sine, 3 Saw>Square, 4 Sine>Saw, 5 PWM, 6 FM Growl, 7 Reese Digital, 8 Vowel, 9 Horn, 10 Fold
    const std::vector<PresetDef>& presets()
    {
        static const std::vector<PresetDef> p = {
            { "Init", {} },
            { "Classic Growl DnB", { { ID::wtIdx, 6 }, { ID::posLo, 0.1f }, { ID::posHi, 0.8f }, { ID::cutLo, 160 }, { ID::cutHi, 3500 },
                                     { ID::res, 0.35f }, { ID::fDrive, 0.25f }, { ID::subLevel, 0.7f }, { ID::finAmt, 0.4f }, { ID::envAtk, 1.5f }, { ID::envRel, 120 } } },
            { "Dubstep Yoi", { { ID::wtIdx, 8 }, { ID::posLo, 0.0f }, { ID::posHi, 1.0f }, { ID::cutLo, 120 }, { ID::cutHi, 2800 }, { ID::res, 0.55f },
                               { ID::filtSlope, 1 }, { ID::envSrc, 1 }, { ID::lfoRate, 2.5f }, { ID::subLevel, 0.6f }, { ID::finAmt, 0.5f } } },
            { "Neuro Formant", { { ID::wtIdx, 7 }, { ID::posLo, 0.2f }, { ID::posHi, 0.9f }, { ID::cutLo, 200 }, { ID::cutHi, 6000 }, { ID::res, 0.5f },
                                 { ID::fDrive, 0.5f }, { ID::width, 0.5f }, { ID::finAmt, 0.6f }, { ID::subLevel, 0.5f } } },
            { "Reese Rumble", { { ID::wtIdx, 4 }, { ID::posLo, 0.3f }, { ID::posHi, 0.6f }, { ID::cutLo, 90 }, { ID::cutHi, 1200 }, { ID::res, 0.2f },
                                { ID::width, 0.7f }, { ID::subLevel, 0.8f }, { ID::vcaRel, 150 }, { ID::envRel, 200 }, { ID::finAmt, 0.35f } } },
            { "Digital Bite", { { ID::wtIdx, 10 }, { ID::posLo, 0.0f }, { ID::posHi, 1.0f }, { ID::cutLo, 300 }, { ID::cutHi, 8000 }, { ID::res, 0.3f },
                                { ID::fDrive, 0.6f }, { ID::finAmt, 0.7f }, { ID::subLevel, 0.4f }, { ID::noise, 0.1f } } },
            { "Sub Weight", { { ID::wtIdx, 2 }, { ID::posLo, 0.0f }, { ID::posHi, 0.3f }, { ID::cutLo, 80 }, { ID::cutHi, 400 }, { ID::subLevel, 1.0f },
                              { ID::oscLevel, 0.5f }, { ID::subShape, 1 }, { ID::finAmt, 0.2f }, { ID::vcaRel, 120 } } },
            { "Horn Stab", { { ID::wtIdx, 9 }, { ID::posLo, 0.2f }, { ID::posHi, 1.0f }, { ID::cutLo, 250 }, { ID::cutHi, 5000 }, { ID::res, 0.25f },
                             { ID::reverb, 0.2f }, { ID::octave, 1 }, { ID::finAmt, 0.4f }, { ID::subLevel, 0.6f } } },
            { "Wobble Saw", { { ID::wtIdx, 3 }, { ID::posLo, 0.0f }, { ID::posHi, 1.0f }, { ID::cutLo, 100 }, { ID::cutHi, 2400 }, { ID::res, 0.6f },
                              { ID::filtSlope, 1 }, { ID::envSrc, 1 }, { ID::lfoRate, 4.f }, { ID::subLevel, 0.7f }, { ID::finAmt, 0.5f } } },
        };
        return p;
    }

}

int BassMorphProcessor::numPresets() { return (int) presets().size(); }
String BassMorphProcessor::presetName (int i) { return presets()[(size_t) jlimit (0, numPresets() - 1, i)].name; }

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout BassMorphProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [] (const char* s) { return ParameterID { s, 1 }; };
    auto fl = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (pid (id), name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    auto lg = [] (float a, float b, float mid) { NormalisableRange<float> r (a, b); r.setSkewForCentre (mid); return r; };
    auto bl = [&] (const char* id, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (pid (id), name, def)); };
    auto ch = [&] (const char* id, const char* name, StringArray s, int def) { l.add (std::make_unique<AudioParameterChoice> (pid (id), name, s, def)); };

    ch (ID::mode, "Mode", kMode, 1);
    fl (ID::classicAmt, "Classic Amount", { 0.f, 1.f }, 0.8f);
    fl (ID::inGain, "Input Gain", { -24.f, 24.f }, 0.f, " dB");
    fl (ID::outGain, "Output", { -24.f, 12.f }, 0.f, " dB");
    ch (ID::envSrc, "Mod Source", kSrc, 0);
    fl (ID::envAmt, "Mod Amount", { 0.f, 1.f }, 1.f);
    fl (ID::denoise, "Denoise", { 0.f, 1.f }, 0.4f);
    fl (ID::lfoRate, "LFO Rate", lg (0.1f, 20.f, 2.f), 2.f, " Hz");
    fl (ID::envAtk, "Follow Attack", lg (0.3f, 100.f, 5.f), 2.f, " ms");
    fl (ID::envRel, "Follow Release", lg (5.f, 1000.f, 100.f), 60.f, " ms");
    bl (ID::wtOn, "Wavetable On", true);
    {
        StringArray n;
        for (int i = 0; i < Wavetable::numBuiltins(); ++i) n.add (Wavetable::builtinName (i));
        ch (ID::wtIdx, "Wavetable", n, 6);
    }
    fl (ID::posLo, "Position Low", { 0.f, 1.f }, 0.15f);
    fl (ID::posHi, "Position High", { 0.f, 1.f }, 0.75f);
    bl (ID::filtOn, "Filter On", true);
    ch (ID::filtType, "Filter Type", kType, 0);
    ch (ID::filtSlope, "Filter Slope", kSlope, 0);
    fl (ID::cutLo, "Cutoff Low", lg (20.f, 20000.f, 500.f), 150.f, " Hz");
    fl (ID::cutHi, "Cutoff High", lg (20.f, 20000.f, 1500.f), 3000.f, " Hz");
    fl (ID::res, "Resonance", { 0.f, 1.f }, 0.3f);
    fl (ID::fDrive, "Filter Drive", { 0.f, 1.f }, 0.2f);
    fl (ID::fMix, "Filter Mix", { 0.f, 1.f }, 1.f);
    l.add (std::make_unique<AudioParameterInt> (pid (ID::note), "Note", 12, 72, 28));
    bl (ID::midiOn, "Follow MIDI", false);
    ch (ID::octave, "Octave", kOct, 1);
    fl (ID::pitch, "Pitch", { -12.f, 12.f }, 0.f, " st");
    fl (ID::oscLevel, "Osc Level", { 0.f, 1.f }, 0.8f);
    fl (ID::vcaAtk, "Attack", lg (0.3f, 60.f, 5.f), 3.f, " ms");
    fl (ID::vcaRel, "Release", lg (5.f, 600.f, 80.f), 70.f, " ms");
    bl (ID::subOn, "Sub On", true);
    fl (ID::subLevel, "Sub Level", { 0.f, 1.f }, 0.65f);
    ch (ID::subShape, "Sub Shape", kShape, 0);
    fl (ID::subDrive, "Sub Drive", { 0.f, 1.f }, 0.15f);
    fl (ID::noise, "Noise", { 0.f, 1.f }, 0.f);
    fl (ID::width, "Width", { 0.f, 1.f }, 0.3f);
    fl (ID::reverb, "Reverb", { 0.f, 1.f }, 0.f);
    fl (ID::eqLo, "EQ Low", { -12.f, 12.f }, 0.f, " dB");
    fl (ID::eqMid, "EQ Mid", { -12.f, 12.f }, 0.f, " dB");
    fl (ID::eqHi, "EQ High", { -12.f, 12.f }, 0.f, " dB");
    bl (ID::finOn, "Finish On", true);
    fl (ID::finAmt, "Finish Amount", { 0.f, 1.f }, 0.4f);
    fl (ID::finTime, "Finish Time", lg (10.f, 500.f, 80.f), 80.f, " ms");
    fl (ID::mix, "Mix", { 0.f, 1.f }, 1.f);
    {
        StringArray n;
        for (int i = 0; i < numPresets(); ++i) n.add (presetName (i));
        ch (ID::preset, "Preset", n, 1);
    }
    return l;
}

//==============================================================================
BassMorphProcessor::BassMorphProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BASSMORPH", createLayout())
{
    lastIdx = (int) *apvts.getRawParameterValue (ID::wtIdx);
    currentWt = cachedBuiltin (lastIdx);
    pendingWt = currentWt;
    hasPending = true;
    startTimerHz (15);
}

bool BassMorphProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == AudioChannelSet::stereo();
}

std::shared_ptr<Wavetable> BassMorphProcessor::cachedBuiltin (int idx)
{
    idx = jlimit (0, (int) builtinCache.size() - 1, idx);
    if (builtinCache[(size_t) idx] == nullptr)
        builtinCache[(size_t) idx] = Wavetable::builtin (idx);
    return builtinCache[(size_t) idx];
}

void BassMorphProcessor::setPending (std::shared_ptr<Wavetable> w)
{
    const SpinLock::ScopedLockType lock (wtLock);
    pendingWt = w;
    currentWt = w;
    hasPending = true;
}

std::shared_ptr<Wavetable> BassMorphProcessor::getDisplayWavetable() const
{
    const SpinLock::ScopedLockType lock (wtLock);
    return currentWt;
}

String BassMorphProcessor::getWavetableName() const
{
    auto w = getDisplayWavetable();
    return w ? w->name : String();
}

void BassMorphProcessor::timerCallback()
{
    const int idx = (int) *apvts.getRawParameterValue (ID::wtIdx);
    if (idx != lastIdx)
    {
        lastIdx = idx;
        customActive = false;
        setPending (cachedBuiltin (idx));
    }
}

String BassMorphProcessor::loadCustomWavetable (const File& f)
{
    String err;
    auto w = Wavetable::fromFile (f, err);
    if (w == nullptr)
        return err.isEmpty() ? String ("Datei konnte nicht gelesen werden") : err;
    customPath = f.getFullPathName();
    customActive = true;
    setPending (w);
    return {};
}

int BassMorphProcessor::effectiveNote() const
{
    const int m = midiNote.load();
    if (*apvts.getRawParameterValue (ID::midiOn) > 0.5f && m >= 0)
        return m;
    return (int) *apvts.getRawParameterValue (ID::note);
}

void BassMorphProcessor::applyPreset (int idx)
{
    idx = jlimit (0, numPresets() - 1, idx);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            const String id = r->paramID;
            if (id == ID::preset || id == ID::mode || id == ID::inGain || id == ID::outGain || id == ID::note
                || id == ID::midiOn || id == ID::mix || id == ID::classicAmt)
                continue;
            r->setValueNotifyingHost (r->getDefaultValue());
        }
    for (auto& kv : presets()[(size_t) idx].v)
        if (auto* r = apvts.getParameter (kv.first))
            r->setValueNotifyingHost (r->convertTo0to1 (kv.second));
    if (auto* r = apvts.getParameter (ID::preset))
        r->setValueNotifyingHost (r->convertTo0to1 ((float) idx));
}

//==============================================================================
void BassMorphProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("wtPath", customActive.load() ? customPath : String(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void BassMorphProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            lastIdx = (int) *apvts.getRawParameterValue (ID::wtIdx);
            customActive = false;
            setPending (cachedBuiltin (lastIdx));
            const String p = vt.getProperty ("wtPath").toString();
            if (p.isNotEmpty() && File (p).existsAsFile())
                loadCustomWavetable (File (p));
        }
}

//==============================================================================
void BassMorphProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    dryL.assign ((size_t) block + 8, 0.f); dryR = wetL = wetR = rvL = rvR = dryL;
    delayBuf.assign ((size_t) (rate * 0.03) + 4, 0.f);
    delayPos = 0;
    svfA.reset(); svfB.reset();
    envF = 0; peakTrack = 0.05f; ampS = subAmpS = modSmooth = 0; duckS = 0; compEnv = 0; compGain = 1;
    reverb.reset();
    reverb.setSampleRate (rate);
    for (auto* f : { &eqLoL, &eqLoR, &eqMidL, &eqMidR, &eqHiL, &eqHiR }) f->reset();
    lastEq[0] = lastEq[1] = lastEq[2] = 1e9f;
}

void BassMorphProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;

    for (auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) midiNote = msg.getNoteNumber();
        else if (msg.isAllNotesOff()) midiNote = -1;
    }

    {
        const SpinLock::ScopedTryLockType lk (wtLock);
        if (lk.isLocked() && hasPending) { wtAudio = pendingWt; hasPending = false; }
    }

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const bool classic = P (ID::mode) < 0.5f;
    const float classicAmt = P (ID::classicAmt);
    const float inG = Decibels::decibelsToGain (P (ID::inGain));
    const float outG = Decibels::decibelsToGain (P (ID::outGain));
    const bool lfoMode = P (ID::envSrc) > 0.5f;
    const float envAmt = classic ? 1.f : P (ID::envAmt);
    const float denoise = P (ID::denoise);
    const float lfoInc = P (ID::lfoRate) / (float) sr;
    const float envAtkC = coef (P (ID::envAtk), sr), envRelC = coef (P (ID::envRel), sr);
    const bool wtOn = P (ID::wtOn) > 0.5f;
    float posLo = P (ID::posLo), posHi = P (ID::posHi);
    const bool filtOn = P (ID::filtOn) > 0.5f;
    const int ftype = (int) P (ID::filtType);
    const bool slope24 = P (ID::filtSlope) > 0.5f;
    float cutLo = P (ID::cutLo), cutHi = P (ID::cutHi);
    const float res = P (ID::res), fDrive = P (ID::fDrive), fMix = P (ID::fMix);
    if (classic)
    {
        posHi = posLo + (posHi - posLo) * (0.25f + 0.75f * classicAmt);
        cutHi = cutLo * std::pow (cutHi / jmax (20.f, cutLo), 0.3f + 0.7f * classicAmt);
    }
    const int note = effectiveNote();
    const int octSel = (int) P (ID::octave);
    const float freq = mtof ((float) note + (float) (octSel - 1) * 12.f + P (ID::pitch));
    const float oscInc = freq / (float) sr;
    const float oscLevel = P (ID::oscLevel);
    const float vcaAtkC = coef (P (ID::vcaAtk), sr), vcaRelC = coef (P (ID::vcaRel), sr);
    const bool subOn = P (ID::subOn) > 0.5f;
    const float subLevel = P (ID::subLevel);
    const int subShape = (int) P (ID::subShape);
    const float subDrive = 1.f + P (ID::subDrive) * 5.f;
    const float noiseAmt = P (ID::noise) * 0.5f, width = P (ID::width), rvAmt = P (ID::reverb);
    const bool finOn = P (ID::finOn) > 0.5f;
    const float finAmt = classic ? classicAmt * 0.6f : P (ID::finAmt);
    const float finRelC = coef (P (ID::finTime), sr);
    const float mixP = P (ID::mix);
    const float wetGain = classic ? (0.4f + 0.6f * classicAmt) : 1.f;

    // EQ
    const float eq[3] { P (ID::eqLo), P (ID::eqMid), P (ID::eqHi) };
    if (eq[0] != lastEq[0] || eq[1] != lastEq[1] || eq[2] != lastEq[2])
    {
        std::copy (eq, eq + 3, lastEq);
        auto lo = dsp::IIR::Coefficients<float>::makeLowShelf (sr, 100.f, 0.7f, Decibels::decibelsToGain (eq[0]));
        auto md = dsp::IIR::Coefficients<float>::makePeakFilter (sr, 1000.f, 0.8f, Decibels::decibelsToGain (eq[1]));
        auto hi = dsp::IIR::Coefficients<float>::makeHighShelf (sr, 8000.f, 0.7f, Decibels::decibelsToGain (eq[2]));
        eqLoL.coefficients = lo; eqLoR.coefficients = lo; eqMidL.coefficients = md; eqMidR.coefficients = md;
        eqHiL.coefficients = hi; eqHiR.coefficients = hi;
    }
    const bool eqOn = std::abs (eq[0]) + std::abs (eq[1]) + std::abs (eq[2]) > 0.01f;

    // Wavetable-Parameter
    const Wavetable* wt = wtAudio.get();
    int level = 0;
    if (wt) level = Wavetable::levelForHarmonics ((float) (sr * 0.5) / jmax (20.f, freq));
    reverb.setParameters ([&] { Reverb::Parameters rp; rp.roomSize = 0.55f; rp.damping = 0.5f; rp.wetLevel = 1.f; rp.dryLevel = 0.f; rp.width = 1.f; return rp; }());

    auto* inL = buffer.getWritePointer (0);
    auto* inR = buffer.getWritePointer (1);

    float peakIn = 0, peakOut = 0, lastMod = 0, lastCut = cutLo;
    bool clipped = false;
    const int dLen = (int) delayBuf.size();
    const int dTap = jmin (dLen - 1, (int) (sr * 0.011));
    const float hpC = 1.f - std::exp (-2.f * pi * 150.f / (float) sr);

    for (int start = 0; start < numSamples; start += (int) dryL.size() - 8)
    {
        const int n = jmin (numSamples - start, (int) dryL.size() - 8);

        for (int i = 0; i < n; ++i)
        {
            const float dl = inL[start + i], dr = inR[start + i];
            dryL[(size_t) i] = dl; dryR[(size_t) i] = dr;
            const float x = 0.5f * (dl + dr) * inG;
            peakIn = jmax (peakIn, std::abs (x));

            // Hüllkurvenfolger
            const float a = std::abs (x);
            envF += (a - envF) * (a > envF ? envAtkC : envRelC);
            peakTrack = jmax (envF, peakTrack - peakTrack * (1.f / (float) (sr * 3.0)));
            peakTrack = jmax (peakTrack, 0.01f);
            const float thr = Decibels::decibelsToGain (-62.f + denoise * 34.f);
            const float gate = smoothstep (thr * 0.6f, thr, envF);
            const float rel = jlimit (0.f, 1.f, envF / peakTrack);
            const float gateRel = smoothstep (0.02f + 0.08f * denoise, 0.10f + 0.15f * denoise, rel);
            float mod;
            if (lfoMode)
            {
                lfoPhase += lfoInc; if (lfoPhase >= 1.f) lfoPhase -= 1.f;
                const float lfo = 0.5f - 0.5f * std::cos (2.f * pi * lfoPhase);
                mod = lfo * gate * gateRel;
            }
            else
                mod = rel * gate * gateRel;
            mod *= envAmt;
            modSmooth += (mod - modSmooth) * 0.2f;
            lastMod = modSmooth;

            // VCA-Hüllkurve (folgt dem Eingang)
            const float ampTarget = std::pow (rel, 1.2f) * gate * gateRel;
            ampS += (ampTarget - ampS) * (ampTarget > ampS ? vcaAtkC : vcaRelC);
            subAmpS += (ampTarget - subAmpS) * (ampTarget > subAmpS ? vcaAtkC : vcaRelC * 0.7f);

            // Oszillator
            float osc = 0.f;
            if (wt != nullptr && wtOn)
            {
                const float p = jlimit (0.f, 1.f, posLo + (posHi - posLo) * modSmooth);
                const float fi = p * (float) (wt->numFrames - 1);
                const int f0 = (int) fi, f1 = jmin (f0 + 1, wt->numFrames - 1);
                const float ft = fi - (float) f0;
                const float ph = oscPhase * (float) Wavetable::N;
                const int pi0 = jmin ((int) ph, Wavetable::N - 1);
                const float fr = ph - (float) pi0;
                const float* A = wt->frame (level, f0);
                const float* B = wt->frame (level, f1);
                const float sa = A[pi0] + (A[pi0 + 1] - A[pi0]) * fr;
                const float sb = B[pi0] + (B[pi0 + 1] - B[pi0]) * fr;
                osc = (sa + (sb - sa) * ft) * oscLevel;
            }
            oscPhase += oscInc; if (oscPhase >= 1.f) oscPhase -= 1.f;

            rng = rng * 1664525u + 1013904223u;
            const float wn = ((float) (rng >> 8) / 8388608.f - 1.f);
            noiseLp += 0.3f * (wn - noiseLp);
            float s = (osc + noiseLp * noiseAmt) * ampS;

            // Filter
            if (filtOn)
            {
                const float fc = jlimit (20.f, 0.45f * (float) sr, cutLo * std::pow (cutHi / jmax (20.f, cutLo), modSmooth));
                lastCut = fc;
                const float g = std::tan (pi * fc / (float) sr);
                const float k = jmax (0.06f, 2.f - 1.94f * res);
                const float drv = 1.f + fDrive * 4.f;
                const float in = std::tanh (s * drv) / (1.f + fDrive * 1.2f);
                float lp, bp, hp;
                svfA.tick (in, g, k, lp, bp, hp);
                float y = ftype == 0 ? lp : (ftype == 1 ? bp * k * 0.9f : hp);
                if (slope24)
                {
                    float l2, b2, h2;
                    svfB.tick (y, g, jmax (0.5f, k), l2, b2, h2);
                    y = ftype == 0 ? l2 : (ftype == 1 ? b2 * 0.9f : h2);
                }
                s = s + (y - s) * fMix;
            }

            // Sub
            float sub = 0.f;
            if (subOn)
            {
                const float ph = subPhase;
                switch (subShape)
                {
                    case 0: sub = std::sin (2.f * pi * ph); break;
                    case 1: sub = 4.f * std::abs (ph - 0.5f) - 1.f; sub = -sub; break;
                    case 2: sub = 2.f * ph - 1.f; sub *= 0.7f; break;
                    default: sub = ph < 0.5f ? 0.6f : -0.6f; break;
                }
                subPhase += oscInc; if (subPhase >= 1.f) subPhase -= 1.f;
                sub = std::tanh (sub * subDrive) / std::tanh (subDrive) * subLevel * subAmpS;
            }

            const float bass = (s + sub) * 0.55f * wetGain;

            // Breite: verzögerte, hochpassgefilterte Kopie als Seitensignal
            delayBuf[(size_t) delayPos] = bass;
            const int rp = (delayPos - dTap + dLen) % dLen;
            const float del = delayBuf[(size_t) rp];
            delayPos = (delayPos + 1) % dLen;
            widthHp += hpC * (del - widthHp);
            const float side = (del - widthHp) * width * 1.2f;
            wetL[(size_t) i] = bass + side;
            wetR[(size_t) i] = bass - side;
        }

        // EQ
        if (eqOn)
            for (int i = 0; i < n; ++i)
            {
                float l = wetL[(size_t) i], r = wetR[(size_t) i];
                l = eqHiL.processSample (eqMidL.processSample (eqLoL.processSample (l)));
                r = eqHiR.processSample (eqMidR.processSample (eqLoR.processSample (r)));
                wetL[(size_t) i] = l; wetR[(size_t) i] = r;
            }

        // Reverb mit Ducking
        if (rvAmt > 0.001f)
        {
            std::copy (wetL.begin(), wetL.begin() + n, rvL.begin());
            std::copy (wetR.begin(), wetR.begin() + n, rvR.begin());
            reverb.processStereo (rvL.data(), rvR.data(), n);
            for (int i = 0; i < n; ++i)
            {
                duckS += (ampS - duckS) * (ampS > duckS ? 0.01f : 0.0005f);
                const float d = 1.f - 0.75f * jlimit (0.f, 1.f, duckS * 1.5f);
                wetL[(size_t) i] += rvL[(size_t) i] * rvAmt * 0.5f * d;
                wetR[(size_t) i] += rvR[(size_t) i] * rvAmt * 0.5f * d;
            }
        }

        // Finish + Mix
        for (int i = 0; i < n; ++i)
        {
            float l = wetL[(size_t) i], r = wetR[(size_t) i];
            if (finOn && finAmt > 0.001f)
            {
                const float det = jmax (std::abs (l), std::abs (r));
                compEnv += (det - compEnv) * (det > compEnv ? 0.02f : finRelC);
                const float thrC = 0.2f;
                const float target = compEnv > thrC ? std::pow (compEnv / thrC, 1.f / (2.f + finAmt * 3.f) - 1.f) : 1.f;
                compGain += (target - compGain) * 0.1f;
                const float mk = 1.f + finAmt * 0.8f;
                l *= compGain * mk; r *= compGain * mk;
                const float dr = 1.f + finAmt * 3.f, nrm = 1.f / std::tanh (dr);
                l = std::tanh (l * dr) * nrm; r = std::tanh (r * dr) * nrm;
            }
            const float dl = dryL[(size_t) i], dr2 = dryR[(size_t) i];
            float ol = (dl * (1.f - mixP) + l * mixP) * outG;
            float orr = (dr2 * (1.f - mixP) + r * mixP) * outG;
            if (std::abs (ol) > 0.999f || std::abs (orr) > 0.999f) clipped = true;
            ol = jlimit (-1.f, 1.f, ol); orr = jlimit (-1.f, 1.f, orr);
            peakOut = jmax (peakOut, std::abs (ol), std::abs (orr));
            inL[start + i] = ol; inR[start + i] = orr;
        }
    }

    dispMod = lastMod;
    dispCut = lastCut;
    dispIn = jmax (peakIn, dispIn.load() * 0.85f);
    dispOut = jmax (peakOut, dispOut.load() * 0.85f);
    if (clipped) { dispClip = true; clipHold = 0.6f; }
    else
    {
        clipHold -= (float) numSamples / (float) sr;
        if (clipHold <= 0.f) dispClip = false;
    }
}

AudioProcessorEditor* BassMorphProcessor::createEditor() { return new BassMorphEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassMorphProcessor(); }

#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

//==============================================================================
// Wavetable: mehrere Frames à 2048 Samples, pro Frame 10 bandbegrenzte Mip-Stufen
// (Stufe 0 = alle Obertöne, jede weitere Stufe halbiert die Obertonzahl) gegen Aliasing.
class Wavetable
{
public:
    static constexpr int N = 2048;
    static constexpr int kStride = N + 1;     // +1 Guard-Sample für Interpolation ohne Wrap
    static constexpr int kLevels = 10;
    static constexpr int kMaxFrames = 256;
    static constexpr int kTopHarmonics = 1000;

    int numFrames = 0;
    juce::String name;

    const float* frame (int level, int f) const noexcept
    {
        return data.data() + (((size_t) level * (size_t) numFrames + (size_t) f) * (size_t) kStride);
    }

    // Mip-Stufe passend zur Obertonzahl, die unterhalb Nyquist liegen darf
    static int levelForHarmonics (float maxHarmonics) noexcept
    {
        if (maxHarmonics >= (float) kTopHarmonics)
            return 0;
        const int l = (int) std::ceil (std::log2 ((float) kTopHarmonics / juce::jmax (1.f, maxHarmonics)));
        return juce::jlimit (0, kLevels - 1, l);
    }

    // Frame bei Position 0..1 (zwischen Frames interpoliert) für die Anzeige
    void displayFrame (float pos01, float* out, int n) const;

    static std::shared_ptr<Wavetable> fromFrames (const std::vector<std::vector<float>>& frames, const juce::String& name);
    static std::shared_ptr<Wavetable> fromFile (const juce::File& file, juce::String& error);

    static int numBuiltins();
    static juce::String builtinName (int index);
    static std::shared_ptr<Wavetable> builtin (int index);

private:
    std::vector<float> data;
};

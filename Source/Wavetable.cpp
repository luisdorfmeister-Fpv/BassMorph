#include "Wavetable.h"
#include <cmath>
#include <functional>

using namespace juce;

namespace
{
    constexpr float twoPi = MathConstants<float>::twoPi;

    inline float frac (float x) { return x - std::floor (x); }
    inline float sawf (float x) { return 2.f * frac (x) - 1.f; }

    struct BuiltinDef
    {
        const char* name;
        int frames;
        std::function<void (float t, std::vector<float>& frame)> gen;
    };

    // Frame aus einer Funktion y(x, t) erzeugen
    std::function<void (float, std::vector<float>&)> fn (std::function<float (float, float)> f)
    {
        return [f] (float t, std::vector<float>& frame)
        {
            for (int i = 0; i < Wavetable::N; ++i)
                frame[(size_t) i] = f ((float) i / (float) Wavetable::N, t);
        };
    }

    // Additive Frames: Summe aus Sinusschwingungen mit Amplituden amp(h, t)
    std::function<void (float, std::vector<float>&)> additive (int maxH, std::function<float (int, float)> amp)
    {
        return [maxH, amp] (float t, std::vector<float>& frame)
        {
            std::fill (frame.begin(), frame.end(), 0.f);
            for (int h = 1; h <= maxH; ++h)
            {
                const float a = amp (h, t);
                if (a < 1.0e-4f)
                    continue;
                for (int i = 0; i < Wavetable::N; ++i)
                    frame[(size_t) i] += a * std::sin (twoPi * (float) ((h * i) % Wavetable::N) / (float) Wavetable::N);
            }
        };
    }

    const std::vector<BuiltinDef>& defs()
    {
        static const std::vector<BuiltinDef> d = [] {
            std::vector<BuiltinDef> v;

            v.push_back ({ "Basic Saw", 1, fn ([] (float x, float) { return sawf (x); }) });
            v.push_back ({ "Basic Square", 1, fn ([] (float x, float) { return x < 0.5f ? 1.f : -1.f; }) });
            v.push_back ({ "Basic Sine", 1, fn ([] (float x, float) { return std::sin (twoPi * x); }) });

            v.push_back ({ "Saw to Square", 64, fn ([] (float x, float t)
                           { return (1.f - t) * sawf (x) + t * (x < 0.5f ? 1.f : -1.f); }) });

            v.push_back ({ "Sine to Saw", 64, fn ([] (float x, float t)
                           { return (1.f - t) * std::sin (twoPi * x) + t * sawf (x); }) });

            v.push_back ({ "PWM Pulse", 64, fn ([] (float x, float t)
                           { return frac (x) < (0.5f - 0.46f * t) ? 1.f : -1.f; }) });

            v.push_back ({ "FM Growl", 64, fn ([] (float x, float t)
                           { return std::sin (twoPi * x + 7.f * t * std::sin (2.f * twoPi * x)); }) });

            v.push_back ({ "Reese Digital", 64, fn ([] (float x, float t)
                           { return sawf (x + 0.35f * t * std::sin (twoPi * x)); }) });

            v.push_back ({ "Vowel Formant", 64, additive (120, [] (int h, float t)
                           {
                               static const float f1[5] = { 800.f, 400.f, 350.f, 450.f, 325.f };
                               static const float f2[5] = { 1150.f, 1700.f, 2000.f, 800.f, 700.f };
                               const float vp = t * 3.999f;
                               const int i = (int) vp;
                               const float fr = vp - (float) i;
                               const float F1 = f1[i] * std::pow (f1[i + 1] / f1[i], fr);
                               const float F2 = f2[i] * std::pow (f2[i + 1] / f2[i], fr);
                               const float fh = (float) h * 120.f;
                               auto g = [] (float f, float c, float bw) { const float d = (f - c) / bw; return std::exp (-0.5f * d * d); };
                               return std::pow ((float) h, -0.6f) * (g (fh, F1, 0.25f * F1 + 60.f) + 0.7f * g (fh, F2, 0.2f * F2 + 80.f) + 0.04f);
                           }) });

            v.push_back ({ "Horn Brass", 64, additive (96, [] (int h, float t)
                           {
                               const float hc = 2.f + 10.f * t;
                               const float d = ((float) h - hc) / (0.6f * hc + 1.f);
                               const float odd = (h % 2) ? 1.f : 0.6f;
                               return odd * (std::pow ((float) h, -0.5f) * std::exp (-0.5f * d * d) + 0.4f / (float) h);
                           }) });

            v.push_back ({ "Fold Lead", 64, fn ([] (float x, float t)
                           { return std::sin ((1.f + 6.f * t) * 1.5708f * std::sin (twoPi * x)); }) });

            return v;
        }();
        return d;
    }
}

int Wavetable::numBuiltins() { return (int) defs().size(); }

String Wavetable::builtinName (int index)
{
    return (index >= 0 && index < numBuiltins()) ? String (defs()[(size_t) index].name) : String ("?");
}

std::shared_ptr<Wavetable> Wavetable::builtin (int index)
{
    if (index < 0 || index >= numBuiltins())
        index = 0;

    const auto& def = defs()[(size_t) index];
    std::vector<std::vector<float>> frames ((size_t) def.frames, std::vector<float> ((size_t) N));

    for (int f = 0; f < def.frames; ++f)
        def.gen (def.frames > 1 ? (float) f / (float) (def.frames - 1) : 0.f, frames[(size_t) f]);

    return fromFrames (frames, def.name);
}

//==============================================================================
std::shared_ptr<Wavetable> Wavetable::fromFrames (const std::vector<std::vector<float>>& frames, const String& name)
{
    auto wt = std::make_shared<Wavetable>();
    const int nf = jlimit (1, kMaxFrames, (int) frames.size());
    wt->numFrames = nf;
    wt->name = name;
    wt->data.assign ((size_t) kLevels * (size_t) nf * (size_t) kStride, 0.f);

    dsp::FFT fft (11);   // 2^11 = 2048
    std::vector<float> spec ((size_t) 2 * N), work ((size_t) 2 * N);

    for (int f = 0; f < nf; ++f)
    {
        const auto& src = frames[(size_t) f];

        // Gleichanteil entfernen, auf Spitze 1 normieren
        double mean = 0.0;
        for (int i = 0; i < N; ++i)
            mean += (double) src[(size_t) i];
        mean /= (double) N;

        float peak = 1.0e-6f;
        for (int i = 0; i < N; ++i)
            peak = jmax (peak, std::abs (src[(size_t) i] - (float) mean));

        std::fill (spec.begin(), spec.end(), 0.f);
        for (int i = 0; i < N; ++i)
            spec[(size_t) i] = (src[(size_t) i] - (float) mean) / peak;

        fft.performRealOnlyForwardTransform (spec.data(), false);

        for (int level = 0; level < kLevels; ++level)
        {
            const int maxH = kTopHarmonics >> level;
            work = spec;

            for (int k = 0; k < N; ++k)
            {
                const int h = k <= N / 2 ? k : N - k;
                if (h > maxH)
                {
                    work[(size_t) (2 * k)] = 0.f;
                    work[(size_t) (2 * k + 1)] = 0.f;
                }
            }

            fft.performRealOnlyInverseTransform (work.data());

            float* dst = wt->data.data() + (((size_t) level * (size_t) nf + (size_t) f) * (size_t) kStride);
            for (int i = 0; i < N; ++i)
                dst[i] = work[(size_t) i];
            dst[N] = dst[0];
        }
    }

    return wt;
}

std::shared_ptr<Wavetable> Wavetable::fromFile (const File& file, String& error)
{
    error = {};

    AudioFormatManager mgr;
    mgr.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (mgr.createReaderFor (file));

    if (reader == nullptr)
    {
        error = "Datei konnte nicht gelesen werden (erwartet: .wav, .aif, .flac)";
        return nullptr;
    }

    const int64 total = reader->lengthInSamples;
    if (total < 64 || total > 64 * 1024 * 1024)
    {
        error = "Datei ist zu kurz oder zu lang für eine Wavetable";
        return nullptr;
    }

    AudioBuffer<float> buf ((int) jmax (1u, reader->numChannels), (int) total);
    reader->read (&buf, 0, (int) total, 0, true, true);

    std::vector<float> mono ((size_t) total, 0.f);
    for (int c = 0; c < buf.getNumChannels(); ++c)
        for (int i = 0; i < (int) total; ++i)
            mono[(size_t) i] += buf.getSample (c, i) / (float) buf.getNumChannels();

    // Framegröße bestimmen (Serum/Vital-Tables: meist 2048)
    int frameSize = 0;
    for (int fs : { 2048, 1024, 4096, 512, 256, 1536, 1280 })
        if (total % fs == 0 && total / fs <= kMaxFrames) { frameSize = fs; break; }

    if (frameSize == 0)
        frameSize = (int) std::min<long long> ((long long) total, 2048LL);   // sonst: erster Zyklus bzw. ganze Datei als ein Frame

    const int nFrames = frameSize == total || total % frameSize != 0 ? 1 : (int) (total / frameSize);

    std::vector<std::vector<float>> frames;
    for (int f = 0; f < nFrames; ++f)
    {
        std::vector<float> out ((size_t) N);
        const int len = nFrames == 1 ? (int) total : frameSize;
        const float* s = mono.data() + (size_t) f * (size_t) frameSize;

        // auf 2048 Samples umrechnen (linear, zyklisch)
        for (int i = 0; i < N; ++i)
        {
            const float p = (float) i * (float) len / (float) N;
            const int i0 = (int) p;
            const float fr = p - (float) i0;
            const int i1 = (i0 + 1) % len;
            out[(size_t) i] = s[i0] + (s[i1] - s[i0]) * fr;
        }
        frames.push_back (std::move (out));
    }

    return fromFrames (frames, file.getFileNameWithoutExtension());
}

void Wavetable::displayFrame (float pos01, float* out, int n) const
{
    const float fp = jlimit (0.f, 1.f, pos01) * (float) (numFrames - 1);
    const int f0 = (int) fp;
    const int f1 = jmin (numFrames - 1, f0 + 1);
    const float ff = fp - (float) f0;
    const float* a = frame (0, f0);
    const float* b = frame (0, f1);

    for (int i = 0; i < n; ++i)
    {
        const float p = (float) i * (float) N / (float) n;
        const int i0 = (int) p;
        const float fr = p - (float) i0;
        const float va = a[i0] + (a[i0 + 1] - a[i0]) * fr;
        const float vb = b[i0] + (b[i0 + 1] - b[i0]) * fr;
        out[i] = va + (vb - va) * ff;
    }
}

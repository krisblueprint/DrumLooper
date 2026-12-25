#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Drumgeluiden die in code worden gesynthetiseerd (geen losse bestanden nodig).
namespace BuiltInDrums
{
    constexpr int count = 6;
    constexpr double sampleRate = 44100.0;

    inline const char* id (int i)
    {
        static const char* ids[] = { "kick", "snare", "hihat", "tom-hoog", "tom-midden", "tom-laag" };
        return ids[i];
    }

    inline const char* displayName (int i)
    {
        static const char* names[] = { "Kick", "Snare", "Hi-hat", "Tom hoog", "Tom midden", "Tom laag" };
        return names[i];
    }

    inline int indexFromId (const juce::String& s)
    {
        for (int i = 0; i < count; ++i)
            if (s == id (i))
                return i;
        return -1;
    }

    namespace detail
    {
        constexpr double twoPi = 6.283185307179586;

        // sinus met dalende toonhoogte (f0 -> f1) en dalend volume
        inline void addTone (float* d, int n, double f0, double f1, double pitchDecay, double ampDecay, float level)
        {
            double phase = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) i / sampleRate;
                const double f = f1 + (f0 - f1) * std::exp (-t / pitchDecay);
                phase += twoPi * f / sampleRate;
                d[i] += level * (float) (std::sin (phase) * std::exp (-t / ampDecay));
            }
        }

        inline void addNoise (float* d, int n, juce::Random& rng, double ampDecay, float level, float highpass)
        {
            float prevIn = 0.0f, prevOut = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) i / sampleRate;
                const float x = rng.nextFloat() * 2.0f - 1.0f;
                const float y = highpass * (prevOut + x - prevIn);   // eenvoudig hoogdoorlaatfilter
                prevIn = x;
                prevOut = y;
                d[i] += level * y * (float) std::exp (-t / ampDecay);
            }
        }

        inline void finish (juce::AudioBuffer<float>& b, float drive)
        {
            auto* d = b.getWritePointer (0);
            const int n = b.getNumSamples();

            if (drive > 0.0f)
                for (int i = 0; i < n; ++i)
                    d[i] = std::tanh (drive * d[i]);

            const float mag = b.getMagnitude (0, n);
            if (mag > 0.0f)
                b.applyGain (0.9f / mag);

            const int fade = juce::jmin (n, 128);   // korte fade-out tegen klikjes
            b.applyGainRamp (0, n - fade, fade, 1.0f, 0.0f);
        }
    }

    inline juce::AudioBuffer<float> make (int index)
    {
        using namespace detail;
        juce::Random rng (1234 + index);

        auto seconds = [] (double s) { return (int) (s * sampleRate); };

        switch (index)
        {
            case 0: // Kick
            {
                juce::AudioBuffer<float> b (1, seconds (0.5));
                b.clear();
                auto* d = b.getWritePointer (0);
                addTone (d, b.getNumSamples(), 160.0, 46.0, 0.028, 0.16, 1.0f);
                addNoise (d, b.getNumSamples(), rng, 0.004, 0.25f, 0.9f);   // attack-klik
                finish (b, 1.8f);
                return b;
            }
            case 1: // Snare
            {
                juce::AudioBuffer<float> b (1, seconds (0.35));
                b.clear();
                auto* d = b.getWritePointer (0);
                const int n = b.getNumSamples();
                addTone (d, n, 240.0, 175.0, 0.02, 0.07, 0.55f);
                addTone (d, n, 360.0, 270.0, 0.02, 0.05, 0.30f);
                addNoise (d, n, rng, 0.075, 0.9f, 0.85f);
                finish (b, 1.3f);
                return b;
            }
            case 2: // Hi-hat (gesloten)
            {
                juce::AudioBuffer<float> b (1, seconds (0.16));
                b.clear();
                auto* d = b.getWritePointer (0);
                const int n = b.getNumSamples();

                // metallisch: zes blokgolven op onderling "valse" frequenties
                const double freqs[] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
                double phases[6] = {};
                float prevIn = 0.0f, prevOut = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) i / sampleRate;
                    float x = 0.0f;
                    for (int k = 0; k < 6; ++k)
                    {
                        phases[k] += freqs[k] * 7.0 / sampleRate;   // hogere harmonischen
                        x += (std::fmod (phases[k], 1.0) < 0.5) ? 1.0f : -1.0f;
                    }
                    x = x / 6.0f + 0.5f * (rng.nextFloat() * 2.0f - 1.0f);

                    const float y = 0.93f * (prevOut + x - prevIn);
                    prevIn = x;
                    prevOut = y;
                    d[i] = y * (float) std::exp (-t / 0.028);
                }
                finish (b, 0.0f);
                return b;
            }
            default: // Toms: hoog, midden, laag
            {
                const int tom = juce::jlimit (0, 2, index - 3);
                const double pitch[]  = { 230.0, 165.0, 115.0 };
                const double decay[]  = { 0.17, 0.22, 0.28 };

                juce::AudioBuffer<float> b (1, seconds (0.7));
                b.clear();
                auto* d = b.getWritePointer (0);
                const int n = b.getNumSamples();
                addTone (d, n, pitch[tom] * 1.6, pitch[tom], 0.045, decay[tom], 1.0f);
                addNoise (d, n, rng, 0.005, 0.15f, 0.9f);
                finish (b, 1.2f);
                return b;
            }
        }
    }
}

#include "ResonatorDsp.h"

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    constexpr int chords[ResonatorDsp::numChords][ResonatorDsp::maxVoices] = {
        { 0, -1, -1, -1 },   // Grundton
        { 0, 12, -1, -1 },   // Oktave
        { 0, 7, 12, -1 },    // Quinte
        { 0, 4, 7, 12 },     // Dur
        { 0, 3, 7, 12 },     // Moll
        { 0, 5, 7, 12 },     // Sus4
        { 0, 4, 7, 11 },     // Dur 7 (maj7)
        { 0, 3, 7, 10 },     // Moll 7
    };

    /** Dämpfungs-Tiefpass y += a (x - y) nach Jot: bei 4 kHz klingt es 'ratio'-mal so lange wie beim Grundton.
        Helligkeit 1 = ratio 1 (kein Filter), 0 = ratio 1/50. Grenzfrequenz nie unter 2 x f (Grundton bleibt frei). */
    double lowpassCoefficient (double brightness, double hz, double t60, double sr)
    {
        const double ratio = std::pow (0.02, 1.0 - juce::jlimit (0.0, 1.0, brightness));
        if (ratio >= 0.9999)
            return 1.0;
        const double low = std::pow (10.0, -3.0 / (hz * t60));            // Verstärkung pro Umlauf, tief
        const double high = std::pow (10.0, -3.0 / (hz * t60 * ratio));   // ... bei der Bezugsfrequenz
        const double r2 = (high / low) * (high / low);
        const double c = std::cos (twoPi * juce::jmin (4000.0, 0.4 * sr) / sr);
        // |H(w)|^2 = (1-p)^2 / (1 - 2 p cos w + p^2) = r2  ->  (1-r2) p^2 - 2 (1 - r2 c) p + (1-r2) = 0, kleinere Lösung
        const double A = 1.0 - r2, B = 1.0 - r2 * c;
        const double p = (B - std::sqrt (juce::jmax (0.0, B * B - A * A))) / A;
        const double minA = 1.0 - std::exp (-twoPi * 2.0 * hz / sr);
        return juce::jlimit (minA, 1.0, 1.0 - p);
    }

    inline float readHermite (const std::vector<float>& line, int mask, int writePos, double d) noexcept
    {
        const double pos = (double) writePos - d;
        const int i = (int) std::floor (pos);
        const float t = (float) (pos - i);
        const float xm1 = line[(size_t) ((i - 1) & mask)], x0 = line[(size_t) (i & mask)];
        const float x1 = line[(size_t) ((i + 1) & mask)], x2 = line[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
}

juce::StringArray ResonatorDsp::chordNames()
{
    // Schlüssel des Wörterbuchs (Source/Strings.cpp), Reihenfolge = gespeicherter Index, nie ändern
    return { "choice.chord.root", "choice.chord.octave", "choice.chord.fifth", "choice.chord.major",
             "choice.chord.minor", "Sus4", "choice.chord.major7", "choice.chord.minor7" };
}

void ResonatorDsp::chordIntervals (int chord, int out[maxVoices])
{
    chord = juce::jlimit (0, numChords - 1, chord);
    for (int v = 0; v < maxVoices; ++v)
        out[v] = chords[chord][v];
}

float ResonatorDsp::limit (float x) noexcept
{
    const float m = std::abs (x);
    if (m <= 0.8f)
        return x;
    return std::copysign (0.8f + 0.2f * std::tanh ((m - 0.8f) / 0.2f), x);
}

void ResonatorDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    int size = 1;
    while (size < (int) (sr / noteToHz (minNote)) + 8)
        size <<= 1;
    mask = size - 1;
    for (auto& v : voices)
    {
        for (auto& l : v.line)
            l.assign ((size_t) size, 0.0f);
        v.hz.reset (sr, 0.03);
        v.level.reset (sr, 0.03);
    }
    decay.reset (sr, 0.05);
    brightness.reset (sr, 0.02);
    mix.reset (sr, 0.02);
    intensity.reset (sr, 0.02);
    reset();
}

void ResonatorDsp::reset()
{
    writePos = 0;
    fresh = true;
    decay.setCurrentAndTargetValue (decay.getTargetValue());
    brightness.setCurrentAndTargetValue (brightness.getTargetValue());
    mix.setCurrentAndTargetValue (mix.getTargetValue());
    intensity.setCurrentAndTargetValue (intensity.getTargetValue());
    for (auto& v : voices)
    {
        for (auto& l : v.line)
            std::fill (l.begin(), l.end(), 0.0f);
        v.lp[0] = v.lp[1] = 0.0f;
        v.hz.setCurrentAndTargetValue (v.hz.getTargetValue());
        v.level.setCurrentAndTargetValue (v.level.getTargetValue());
        configure (v);
    }
}

void ResonatorDsp::configure (Voice& v)
{
    const double f = v.hz.getCurrentValue();
    const double w = twoPi * f / sampleRate;
    v.a = lowpassCoefficient (brightness.getCurrentValue(), f, decay.getCurrentValue(), sampleRate);

    // Tiefpass bei f: Betrag (für exakte T60) und Phasenverzögerung (für exakte Stimmung)
    const double b = 1.0 - v.a;
    const double re = 1.0 - b * std::cos (w), im = b * std::sin (w);
    const double lpGain = v.a / std::sqrt (re * re + im * im);
    const double lpDelay = v.a >= 1.0 ? 0.0 : std::atan2 (im, re) / w;

    v.delay = juce::jmax (3.0, sampleRate / f - lpDelay);
    // Pro Umlauf (1/f s) fällt der Grundton um g * lpGain; T60: (g * lpGain)^(f * T60) = 10^-3
    const double perLoop = std::pow (10.0, -3.0 / (f * decay.getCurrentValue()));
    v.g = juce::jmin (0.99995, perLoop / lpGain);
    v.norm = 2.0 * std::sqrt (1.0 - juce::jmin (0.9999, v.g));   // breitbandig etwa gleich laut (gemessen)
}

void ResonatorDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    int intervals[maxVoices];
    chordIntervals (s.chord, intervals);
    int active = 0;
    for (int v = 0; v < maxVoices; ++v)
        active += intervals[v] >= 0 ? 1 : 0;

    const float root = juce::jlimit (minNote, maxNote, s.note);
    for (int v = 0; v < maxVoices; ++v)
    {
        if (intervals[v] >= 0)
            voices[v].hz.setTargetValue ((float) noteToHz (root + intervals[v]));   // stumme Stimmen behalten ihre Tonhöhe
        voices[v].level.setTargetValue (intervals[v] >= 0 ? 1.0f / std::sqrt ((float) active) : 0.0f);
    }
    decay.setTargetValue (juce::jlimit (0.01f, 10.0f, s.decayMs / 1000.0f));
    intensity.setTargetValue (juce::Decibels::decibelsToGain (18.0f * juce::jlimit (0.0f, 1.0f, s.intensity)));
    brightness.setTargetValue (juce::jlimit (0.0f, 1.0f, s.brightness));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));

    if (fresh)
    {
        fresh = false;
        decay.setCurrentAndTargetValue (decay.getTargetValue());
        brightness.setCurrentAndTargetValue (brightness.getTargetValue());
        mix.setCurrentAndTargetValue (mix.getTargetValue());
        intensity.setCurrentAndTargetValue (intensity.getTargetValue());
        for (auto& v : voices)
        {
            v.hz.setCurrentAndTargetValue (v.hz.getTargetValue());
            v.level.setCurrentAndTargetValue (v.level.getTargetValue());
            configure (v);
        }
    }

    const int n = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    for (int i = 0; i < n; ++i)
    {
        const bool global = decay.isSmoothing() || brightness.isSmoothing();
        decay.getNextValue();
        brightness.getNextValue();
        const float wet = mix.getNextValue();
        const float boost = intensity.getNextValue();

        float levels[maxVoices];
        for (auto& v : voices)
        {
            const bool moving = v.hz.isSmoothing();
            v.hz.getNextValue();
            if (moving || global)
                configure (v);
        }
        for (int v = 0; v < maxVoices; ++v)
            levels[v] = voices[v].level.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* x = buffer.getWritePointer (ch);
            const float dry = x[i];
            float y = 0.0f;
            for (int k = 0; k < maxVoices; ++k)
            {
                auto& v = voices[k];
                auto& line = v.line[ch];
                v.lp[ch] += (float) v.a * (readHermite (line, mask, writePos, v.delay) - v.lp[ch]);
                const float out = dry + (float) v.g * v.lp[ch];
                line[(size_t) writePos] = out;
                y += levels[k] * (float) v.norm * out;
            }
            x[i] = dry + wet * (limit (boost * y) - dry);
        }
        writePos = (writePos + 1) & mask;
    }

    for (auto& v : voices)
        for (auto& l : v.lp)
            if (std::abs (l) < 1.0e-20f)
                l = 0.0f;
}

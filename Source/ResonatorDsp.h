#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

/** DSP von FH Resonator: bis zu vier gestimmte Resonatoren (rückgekoppelte Kammfilter, wie mitschwingende Saiten),
    ohne Latenz. Tonhöhe = Grundton (MIDI-Note, A4 = 440 Hz), Akkord = welche Töne mitschwingen, Abklingen = T60 des
    Grundtons (exakt, die Dämpfung wird ausgeglichen), Helligkeit = wie lange die Obertöne im Verhältnis klingen
    (Jot-Dämpfung: bei 0 % klingen die höchsten Frequenzen 50-mal kürzer als der Grundton).
    Jede Stimme ist gestimmt: die Phasenverzögerung des Dämpfungs-Tiefpasses wird von der Verzögerung abgezogen.
    Pegel: breitbandige Signale kommen etwa gleich laut heraus; ein Schutzbegrenzer hält den Effekt unter 0 dBFS.
    Intensität hebt die Resonatoren um bis zu 18 dB an, der Schutzbegrenzer macht daraus einen dichteren Klang.
    Akkord- und Tonwechsel gleiten (Stimmen gleiten in der Tonhöhe, unbenutzte Stimmen blenden aus). */
class ResonatorDsp
{
public:
    static constexpr int maxVoices = 4, numChords = 8;
    static constexpr float minNote = 24.0f, maxNote = 96.0f;

    struct Settings
    {
        float note = 48.0f;        // MIDI-Note 24..96 (C1..C7)
        int chord = 0;             // 0..numChords-1
        float decayMs = 150.0f;    // 10..10000 (T60 des Grundtons)
        float brightness = 0.6f;   // 0..1
        float mix = 0.5f;          // 0..1
        float intensity = 0.0f;    // 0..1 = +0..18 dB in den Schutzbegrenzer (lauter, dichter)
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    void process (juce::AudioBuffer<float>&, const Settings&);

    static juce::StringArray chordNames();
    /** Halbtöne über dem Grundton je Stimme; -1 = Stimme stumm. */
    static void chordIntervals (int chord, int out[maxVoices]);
    static double noteToHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

    /** Schutzbegrenzer: linear bis 0,8, darüber weich bis höchstens 1,0. */
    static float limit (float x) noexcept;

private:
    struct Voice
    {
        std::vector<float> line[2];
        float lp[2] {};
        double delay = 100.0, a = 1.0, g = 0.0, norm = 0.0;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> hz { 130.0f };
        juce::SmoothedValue<float> level { 0.0f };
    };

    void configure (Voice&);

    double sampleRate = 44100.0;
    int mask = 0, writePos = 0;
    bool fresh = true;   // nach prepare/reset: erste Einstellungen direkt übernehmen, nicht hingleiten
    Voice voices[maxVoices];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> decay { 0.15f };
    juce::SmoothedValue<float> brightness { 0.6f }, mix { 0.5f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> intensity { 1.0f };
};

// Messprogramm für FH Resonator - läuft im Release-CI, Release nur wenn alles grün ist.
#include "ResonatorDsp.h"
#include "PbTest.h"

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    ResonatorDsp::Settings make (float note, int chord, float decayMs = 1500.0f, float brightness = 0.6f, float mix = 1.0f)
    {
        ResonatorDsp::Settings s;
        s.note = note;
        s.chord = chord;
        s.decayMs = decayMs;
        s.brightness = brightness;
        s.mix = mix;
        return s;
    }

    /** Impulsantwort (Mix 100 %). */
    Buffer impulseResponse (const ResonatorDsp::Settings& s, double seconds, double rate = sr)
    {
        ResonatorDsp dsp;
        dsp.prepare (rate, 512, 2);
        auto x = impulse ((int) (seconds * rate), 0);
        auto prime = silence (0.01, rate);
        dsp.process (prime, s);
        dsp.reset();
        dsp.process (x, s);
        return x;
    }

    /** Frequenz mit dem größten Anteil zwischen lo und hi (Goertzel, 1-s-Fenster ab 0,1 s). */
    double strongestBetween (const Buffer& b, double lo, double hi, double rate = sr)
    {
        double best = -1.0, bestHz = lo;
        for (double hz = lo; hz <= hi; hz += 0.1)
        {
            const double m = magnitudeAt (b, hz, rate, 0, (int) (0.1 * rate), (int) rate);
            if (m > best) { best = m; bestHz = hz; }
        }
        return bestHz;
    }
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    Report r ("FH Resonator");

    // Gestimmt: A3 = 220 Hz, auch mit starker Dämpfung (Tiefpass-Verzögerung ausgeglichen)
    for (float brightness : { 1.0f, 0.5f, 0.1f })
    {
        const auto ir = impulseResponse (make (57.0f, 0, 3000.0f, brightness), 1.2);
        const auto f = strongestBetween (ir, 214.0, 226.0);
        r.check (std::abs (f - 220.0) <= 0.15, "Helligkeit " + fmt (brightness * 100.0f, 0) + " %: A3 schwingt bei " + fmt ((float) f, 2) + " Hz (soll 220)");
    }

    // Akkord Dur auf C3: C3, E3, G3, C4 schwingen, D3 nicht
    {
        const auto ir = impulseResponse (make (48.0f, 3, 3000.0f, 0.8f), 1.2);
        const auto at = [&] (double note) { return toDb (magnitudeAt (ir, ResonatorDsp::noteToHz (note), sr, 0, 4800, 48000)); };
        const float d3 = at (50.0);
        const float c3 = at (48.0), e3 = at (52.0), g3 = at (55.0), c4 = at (60.0);
        r.check (juce::jmin (c3, e3, juce::jmin (g3, c4)) > d3 + 20.0f,
                 "Dur auf C3: C3 " + fmt (c3, 1) + ", E3 " + fmt (e3, 1) + ", G3 " + fmt (g3, 1) + ", C4 " + fmt (c4, 1) + " dB; D3 " + fmt (d3, 1) + " dB");
        int iv[ResonatorDsp::maxVoices];
        ResonatorDsp::chordIntervals (7, iv);
        r.check (iv[0] == 0 && iv[1] == 3 && iv[2] == 7 && iv[3] == 10, "Moll 7 = Grundton, kleine Terz, Quinte, kleine Septime");
    }

    // Abklingen = T60 des Grundtons: in 0,5 s fällt er um 30 dB bei 1 s Abklingzeit (auch gedämpft)
    for (float brightness : { 1.0f, 0.3f })
    {
        const auto ir = impulseResponse (make (45.0f, 0, 1000.0f, brightness), 1.5);
        const double f = ResonatorDsp::noteToHz (45.0);   // 110 Hz
        const auto a = toDb (magnitudeAt (ir, f, sr, 0, (int) (0.2 * sr), 4800));
        const auto b = toDb (magnitudeAt (ir, f, sr, 0, (int) (0.7 * sr), 4800));
        r.check (near (a - b, 30.0f, 2.0f), "Abklingen 1 s, Helligkeit " + fmt (brightness * 100.0f, 0) + " %: Grundton fällt in 0,5 s um " + fmt (a - b, 1) + " dB (soll 30)");
    }

    // Helligkeit: wenig Helligkeit = hohe Obertöne klingen schneller ab
    {
        const auto bright = impulseResponse (make (45.0f, 0, 2000.0f, 1.0f), 1.0), dark = impulseResponse (make (45.0f, 0, 2000.0f, 0.2f), 1.0);
        const auto h = [&] (const Buffer& b) { return toDb (magnitudeAt (b, 110.0 * 16, sr, 0, (int) (0.5 * sr), 4800) / magnitudeAt (b, 110.0, sr, 0, (int) (0.5 * sr), 4800)); };
        r.check (h (dark) < h (bright) - 20.0f, "16. Oberton nach 0,5 s: hell " + fmt (h (bright), 1) + " dB, dunkel " + fmt (h (dark), 1) + " dB (relativ zum Grundton)");
    }

    // Stabil und begrenzt: Rauschen 0 dBFS, längstes Abklingen, alle Akkorde, und Dauerton genau auf dem Grundton
    {
        bool ok = true;
        float worst = 0.0f;
        for (int chord = 0; chord < ResonatorDsp::numChords; ++chord)
        {
            const auto s = make (36.0f + 6.0f * chord, chord, 10000.0f, 1.0f);
            ResonatorDsp dsp;
            dsp.prepare (sr, 512, 2);
            auto x = noise (2.0, sr, 1.0f);
            dsp.process (x, s);
            ok = ok && allFinite (x);
            worst = juce::jmax (worst, peak (x));
        }
        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto y = sine (ResonatorDsp::noteToHz (57.0), 4.0, sr, 1.0f);
        dsp.process (y, make (57.0f, 0, 10000.0f, 1.0f));
        ok = ok && allFinite (y);
        worst = juce::jmax (worst, peak (y));
        r.check (ok && worst <= 1.0f, "Abklingen 10 s, Rauschen und Dauerton 0 dBFS, alle Akkorde: Spitze " + fmt (worst, 3) + " (Schutzbegrenzer, nie über 1,0)");
    }

    // Pegel: Rauschen kommt etwa gleich laut heraus (innerhalb 6 dB), Grundton-Akkord und voller Akkord
    for (int chord : { 0, 6 })
    {
        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = noise (3.0, sr, 0.1f);
        const auto before = rmsDb (x, (int) sr);
        dsp.process (x, make (48.0f, chord, 1500.0f, 0.6f));
        const auto change = rmsDb (x, (int) sr) - before;
        r.check (std::abs (change) < 6.0f, "Rauschen -20 dB, Akkord " + ResonatorDsp::chordNames()[chord] + ": Pegel " + fmt (change, 1) + " dB (soll ~0)");
    }

    // Standardwerte (C3 Dur, 150 ms, Mix 50 %): 1 kHz bei -18 dBFS etwa gleich laut, kurzer Nachklang
    {
        const ResonatorDsp::Settings s;
        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        const float level = juce::Decibels::decibelsToGain (-18.0f);
        auto x = sine (1000.0, 2.0, sr, level);
        dsp.process (x, s);
        const auto tone = toDb (magnitudeAt (x, 1000.0, sr, 0, 48000, 48000) / level);
        r.check (std::abs (tone) < 3.0f, "Standardwerte, -18 dBFS: 1 kHz " + fmt (tone, 1) + " dB (soll ~0)");

        const auto ir = impulseResponse (s, 1.0);
        int last = 0;
        for (int i = 0; i < ir.getNumSamples(); ++i)
            if (std::abs (ir.getSample (0, i)) > 0.001f)   // -60 dB
                last = i;
        const float tail = (float) last / (float) sr;
        r.check (tail < 0.2f, "Standardwerte: Nachklang bis -60 dB nach " + juce::String (juce::roundToInt (tail * 1000.0f)) + " ms (Abklingen 150 ms)");
    }

    // Intensität: hebt die Resonatoren an, der Schutzbegrenzer hält den Ausgang unter 1,0
    {
        float levels[2], peaks[2];
        for (int i = 0; i < 2; ++i)
        {
            auto s = make (48.0f, 3, 1000.0f, 0.6f);
            s.intensity = (float) i;
            ResonatorDsp dsp;
            dsp.prepare (sr, 512, 2);
            auto x = noise (2.0, sr, 0.05f);
            dsp.process (x, s);
            levels[i] = rmsDb (x, (int) sr);
            peaks[i] = peak (x);
        }
        r.check (levels[1] > levels[0] + 12.0f && peaks[1] <= 1.0f,
                 "Intensität 0 / 100 %, Rauschen -26 dB: " + fmt (levels[0], 1) + " / " + fmt (levels[1], 1) + " dBFS, Spitze " + fmt (peaks[1], 2));
    }

    // Kürzestes Abklingen (10 ms) bleibt stabil und gestimmt genug, um zu klingen
    {
        const auto ir = impulseResponse (make (36.0f, 7, 10.0f, 0.0f), 0.5);
        r.check (allFinite (ir) && peakDb (ir, (int) (0.1 * sr)) < -60.0f, "Abklingen 10 ms, tiefster Ton, Helligkeit 0: stabil, nach 100 ms " + fmt (peakDb (ir, (int) (0.1 * sr)), 1) + " dB");
    }

    // Klingt aus, Stille bleibt still
    {
        const auto ir = impulseResponse (make (48.0f, 3, 1000.0f, 0.6f), 3.0);
        r.check (peakDb (ir, (int) (2.5 * sr)) < -90.0f, "Abklingen 1 s: nach 2,5 s " + fmt (peakDb (ir, (int) (2.5 * sr)), 1) + " dB");

        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto quiet = silence (0.5, sr);
        dsp.process (quiet, make (48.0f, 3, 10000.0f));
        r.check (peak (quiet) == 0.0f, "Stille bleibt still");
    }

    // Latenz 0: Antwort beginnt im Impuls-Sample; Mix 0 = unverändert
    {
        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = impulse (4096, 200);
        dsp.process (x, make (48.0f, 0, 1500.0f, 0.6f, 0.5f));
        r.check (peak (x, 0, 200) == 0.0f && std::abs (x.getSample (0, 200)) > 0.4f, "Latenz 0: Antwort beginnt im Impuls-Sample");

        ResonatorDsp dsp0;
        dsp0.prepare (sr, 512, 2);
        auto n = noise (0.5, sr, 0.5f);
        auto ref = n;
        dsp0.process (n, make (60.0f, 5, 5000.0f, 0.5f, 0.0f));
        float diff = 0.0f;
        for (int i = 0; i < n.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (n.getSample (0, i) - ref.getSample (0, i)));
        r.check (diff < 1.0e-6f, "Mix 0 %: Signal unverändert");
    }

    // Ton, Akkord, Abklingen, Helligkeit, Mix umschalten: kein Sprung
    {
        ResonatorDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = sine (110.0, 4.0, sr, 0.25f);
        for (int start = 0, block = 0; start < x.getNumSamples(); start += 256, ++block)
        {
            ResonatorDsp::Settings s;
            s.note = (block / 12) % 2 == 0 ? 45.0f : 52.0f;
            s.chord = (block / 17) % ResonatorDsp::numChords;
            s.decayMs = (block / 9) % 2 == 0 ? 300.0f : 3000.0f;
            s.brightness = (block / 11) % 2 == 0 ? 0.0f : 0.3f;
            s.mix = (block / 7) % 2 == 0 ? 1.0f : 0.5f;
            s.intensity = (block / 13) % 2 == 0 ? 0.0f : 0.8f;
            juce::AudioBuffer<float> view (x.getArrayOfWritePointers(), 2, start, juce::jmin (256, x.getNumSamples() - start));
            dsp.process (view, s);
        }
        r.check (maxStep (x) < 0.06f && allFinite (x), "Ton/Akkord/Abklingen/Helligkeit/Mix umschalten ohne Sprung (größter Schritt " + fmt (maxStep (x), 4) + ")");
    }

    // Mono, 96 kHz: gestimmt
    {
        ResonatorDsp mono;
        mono.prepare (96000.0, 512, 1);
        auto x = impulse (96000 * 2, 0, 1);
        mono.process (x, make (69.0f, 0, 3000.0f, 0.5f));
        const auto f = strongestBetween (x, 430.0, 450.0, 96000.0);
        r.check (std::abs (f - 440.0) <= 0.15, "Mono, 96 kHz: A4 bei " + fmt ((float) f, 2) + " Hz");
    }

    return r.finish();
}

#include "PbPlugin.h"
#include "ResonatorDsp.h"

using namespace juce;

namespace
{
    /** Notenname in wissenschaftlicher Schreibweise (60 = C4). */
    String noteName (int note) { return MidiMessage::getMidiNoteName (note, true, true, 4); }
}

/** FH Resonator: Tonhöhe, Akkord, Abklingen, Helligkeit, Mix - ohne Latenz. */
class ResonatorProcessor : public pb::Processor
{
public:
    ResonatorProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (std::make_unique<pb::Translated<AudioParameterFloat>> (
            ParameterID { "note", 1 }, "param.note", NormalisableRange<float> (ResonatorDsp::minNote, ResonatorDsp::maxNote, 1.0f), 48.0f,
            AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return noteName (roundToInt (v)); })
                .withValueFromStringFunction ([] (const String& text)
                {
                    for (int n = (int) ResonatorDsp::minNote; n <= (int) ResonatorDsp::maxNote; ++n)
                        if (noteName (n).equalsIgnoreCase (text.trim()))
                            return (float) n;
                    return text.getFloatValue();
                })));
        layout.add (pb::choiceParam ("chord", "param.chord", ResonatorDsp::chordNames(), 3));
        layout.add (pb::msParam ("decay", "param.decay", 10.0f, 10000.0f, 150.0f));
        layout.add (pb::percentParam ("brightness", "param.brightness", 0.6f));
        layout.add (pb::percentParam ("mix", "param.mix", 0.5f));
        layout.add (pb::percentParam ("intensity", "param.intensity", 0.0f));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "note", "chord", "decay", "brightness", "mix", "intensity" }; }
    Point<int> getEditorSize() const override { return { 740, 340 }; }

    // 7g: Tonhöhe und Akkord als Auswahl-Knopf mit Panel. Die Tonhöhe ist ein Float-Parameter mit der MIDI-Note als
    // Wert (24..96), daher firstMidiNote 0. Akkord-Gruppen in der Reihenfolge der Optionen (chordNames).
    pb::ControlStyle getControlStyle (const String& id) const override
    {
        pb::ControlStyle s;
        if (id == "note")
            s.widget = pb::Widget::picker;
        if (id == "chord")
        {
            s.widget = pb::Widget::picker;
            s.picker = pb::ControlStyle::Picker::chord;
            const auto names = ResonatorDsp::chordNames();
            const auto e = [&] (int i, Array<int> intervals) { return ds::AluChordPanel::Entry { pb::tr (names[i]), intervals }; };
            s.chordGroups = { { pb::tr ("chord.single"),   { e (0, { 0 }), e (1, { 0 }), e (2, { 0, 7 }) }, 1 },
                              { pb::tr ("chord.triads"),   { e (3, { 0, 4, 7 }), e (4, { 0, 3, 7 }), e (5, { 0, 5, 7 }) }, 0 },
                              { pb::tr ("chord.sevenths"), { e (6, { 0, 4, 7, 11 }), e (7, { 0, 3, 7, 10 }) }, 1 } };
        }
        return s;
    }

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (C3, Dur, Abklingen 150 ms, Helligkeit 60 %, Mix 50 %, Intensität 0 %).
    // Tonhöhe als MIDI-Note (48 = C3); Akkord: 0 Grundton, 1 Oktave, 2 Quinte, 3 Dur, 4 Moll, 5 Sus4, 6 Dur 7, 7 Moll 7
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Dezent", "Leichter Ton",               { { "note", 48 }, { "chord", 0 }, { "decay", 80 },  { "mix", 25 } } },
            { "Dezent", "Oktaven schimmern",          { { "note", 60 }, { "chord", 1 }, { "decay", 200 }, { "brightness", 75 }, { "mix", 30 } } },

            { "Drums", "Snare gestimmt",              { { "note", 55 }, { "chord", 2 }, { "decay", 120 }, { "brightness", 50 }, { "mix", 40 } } },
            { "Drums", "Kick mit Ton",                { { "note", 33 }, { "chord", 0 }, { "decay", 250 }, { "brightness", 30 }, { "mix", 45 } } },
            { "Drums", "Becken als Akkord",           { { "note", 64 }, { "chord", 6 }, { "decay", 400 }, { "brightness", 80 }, { "mix", 35 } } },

            { "Akkorde", "Dur-Klang",              { { "note", 48 }, { "chord", 3 }, { "decay", 600 }, { "mix", 55 } } },
            { "Akkorde", "Moll-Stimmung",          { { "note", 45 }, { "chord", 7 }, { "decay", 900 }, { "brightness", 45 }, { "mix", 60 } } },
            { "Akkorde", "Offene Quinte",          { { "note", 41 }, { "chord", 2 }, { "decay", 1200 }, { "brightness", 55 }, { "mix", 60 } } },

            { "Kreativ", "Klangschale",               { { "note", 57 }, { "chord", 2 }, { "decay", 4000 }, { "brightness", 70 }, { "mix", 70 }, { "intensity", 40 } } },
            { "Kreativ", "Endloser Hall in Dur",      { { "note", 48 }, { "chord", 6 }, { "decay", 10000 }, { "brightness", 60 }, { "mix", 80 }, { "intensity", 60 } } },
        };
    }
    std::unique_ptr<Component> createDisplay() override;

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override { dsp.process (buffer, settings()); }

    ResonatorDsp::Settings settings() const
    {
        ResonatorDsp::Settings s;
        s.note = param ("note");
        s.chord = roundToInt (param ("chord"));
        s.decayMs = param ("decay");
        s.brightness = param ("brightness");
        s.mix = param ("mix");
        s.intensity = param ("intensity");
        return s;
    }

private:
    ResonatorDsp dsp;
};

/** Anzeige: Klaviatur C1..B7 - die mitschwingenden Töne leuchten, darüber Grundton und Akkord. */
class KeyboardDisplay : public pb::Display, private Timer
{
public:
    explicit KeyboardDisplay (ResonatorProcessor& p) : processor (p)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    ~KeyboardDisplay() override { stopTimer(); }

    /** Klaviatur C1..B7 (7a): weiße Tasten graphit, schwarze dunkler, Akkordtöne in pc mit Glow. Oben links Grundton
        und Akkord (readout, Großbuchstaben), rechts Frequenz und Umfang in scale. Farben nur aus dem Theme oder pc. */
    void paintContent (Graphics& g, Rectangle<float> bounds, const ds::AluTheme& t, Colour pc) override
    {
        const auto s = processor.settings();
        const int root = roundToInt (s.note);
        int intervals[ResonatorDsp::maxVoices];
        ResonatorDsp::chordIntervals (s.chord, intervals);
        auto lit = [&] (int note)
        {
            for (int v : intervals)
                if (v >= 0 && root + v == note)
                    return true;
            return false;
        };

        auto area = bounds.reduced (10.0f, 8.0f);
        auto header = area.removeFromTop (16.0f).withTrimmedLeft (2.0f).withTrimmedRight (2.0f);
        g.setColour (t.readout);
        g.setFont (ds::alu::font (12.5f, ds::Weight::bold, true));
        g.drawText (ds::alu::upper (noteName (root) + " " + pb::tr (ResonatorDsp::chordNames()[jlimit (0, ResonatorDsp::numChords - 1, s.chord)])),
                    header, Justification::centredLeft);
        g.setColour (t.scale);
        g.setFont (ds::alu::scaleFont());
        g.drawText (String (ResonatorDsp::noteToHz (root), 1) + String::fromUTF8 (" Hz · C1–B7"), header, Justification::centredRight);

        area.removeFromTop (8.0f);
        constexpr int first = 24, last = 107;   // C1 .. B7
        constexpr int numWhite = 7 * 7;
        const float whiteW = area.getWidth() / numWhite;
        const float blackW = whiteW * 0.6f, blackH = area.getHeight() * 0.6f;
        const auto isBlack = [] (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; };

        // weiße Tasten (graphit, Fuge 2 px)
        int white = 0;
        for (int n = first; n <= last; ++n)
        {
            if (isBlack (n))
                continue;
            const auto key = Rectangle<float> (area.getX() + white * whiteW, area.getY(), whiteW, area.getHeight()).reduced (1.0f, 0.0f);
            Path p;
            p.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 2.0f, 2.0f, false, false, true, true);
            if (lit (n))
                ds::alu::fillGlow (g, p, pc, 4.0f);
            else
            {
                g.setColour (t.keyBlackTop);
                g.fillPath (p);
            }
            ++white;
        }

        // schwarze Tasten (dunkler als die weißen, mit Fuge in Muldenfarbe)
        white = 0;
        for (int n = first; n <= last; ++n)
        {
            if (! isBlack (n))
            {
                ++white;
                continue;
            }
            const Rectangle<float> key (area.getX() + white * whiteW - blackW * 0.5f, area.getY(), blackW, blackH);
            g.setColour (t.wellTop);
            g.fillRect (key.expanded (1.0f, 0.0f).withHeight (blackH + 1.0f));
            Path p;
            p.addRoundedRectangle (key.getX(), key.getY(), key.getWidth(), key.getHeight(), 2.0f, 2.0f, false, false, true, true);
            if (lit (n))
                ds::alu::fillGlow (g, p, pc, 4.0f);
            else
            {
                g.setColour (t.wellBottom);
                g.fillPath (p);
            }
        }
    }

private:
    void timerCallback() override
    {
        const auto s = processor.settings();
        const auto key = String (roundToInt (s.note)) + "/" + String (s.chord);
        if (key != lastKey)
        {
            lastKey = key;
            repaint();
        }
    }

    ResonatorProcessor& processor;
    String lastKey;
};

std::unique_ptr<Component> ResonatorProcessor::createDisplay() { return std::make_unique<KeyboardDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonatorProcessor(); }

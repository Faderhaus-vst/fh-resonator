// FH Resonator: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.note",       "Pitch",      "Tonhöhe" },
        { "param.chord",      "Chord",      "Akkord" },
        { "param.decay",      "Decay",      "Abklingen" },
        { "param.brightness", "Brightness", "Helligkeit" },
        { "param.mix",        "Mix",        "Mix" },
        { "param.intensity",  "Intensity",  "Intensität" },

        // Auswahl (Reihenfolge in ResonatorDsp::chordNames, Sus4 ist in beiden Sprachen gleich)
        { "choice.chord.root",   "Root",    "Grundton" },
        { "choice.chord.octave", "Octave",  "Oktave" },
        { "choice.chord.fifth",  "Fifth",   "Quinte" },
        { "choice.chord.major",  "Major",   "Dur" },
        { "choice.chord.minor",  "Minor",   "Moll" },
        { "choice.chord.major7", "Major 7", "Dur 7" },
        { "choice.chord.minor7", "Minor 7", "Moll 7" },

        // Gruppen im Akkord-Panel (7g)
        { "chord.triads",   "Triads",        "Dreiklänge" },
        { "chord.sevenths", "Seventh chords", "Vierklänge" },
        { "chord.single",   "Single",        "Einzeln" },

        // Werks-Presets (Kategorien Dezent, Kreativ stehen im Kit)
        { "Akkorde",              "Chords",               "Akkorde" },
        { "Leichter Ton",         "Light Tone",           "Leichter Ton" },
        { "Oktaven schimmern",    "Shimmering Octaves",   "Oktaven schimmern" },
        { "Snare gestimmt",       "Tuned Snare",          "Snare gestimmt" },
        { "Kick mit Ton",         "Tonal Kick",           "Kick mit Ton" },
        { "Becken als Akkord",    "Cymbal Chord",         "Becken als Akkord" },
        { "Dur-Klang",            "Major Sound",          "Dur-Klang" },
        { "Moll-Stimmung",        "Minor Mood",           "Moll-Stimmung" },
        { "Offene Quinte",        "Open Fifth",           "Offene Quinte" },
        { "Klangschale",          "Singing Bowl",         "Klangschale" },
        { "Endloser Hall in Dur", "Endless Major Reverb", "Endloser Hall in Dur" },
    };
    return table;
}

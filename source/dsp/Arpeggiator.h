#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace lumen
{
    // Tempo-synced arpeggiator working on the MIDI stream before the synth.
    // It keeps track of held notes even while off, so switching it on while
    // holding a chord works. Timing is sample-accurate within a block.
    class Arpeggiator
    {
    public:
        struct Settings
        {
            bool on = false;
            int mode = 0;          // Up, Down, Up/Down, Random, As Played
            double stepBeats = 0.25;
            int octaves = 1;
            float gate = 0.6f;
        };

        void prepare (double sampleRate);
        void reset();

        // Replaces the note events in `midi` with arpeggiated ones when on.
        void process (juce::MidiBuffer& midi, int numSamples, double bpm, const Settings& settings);

    private:
        void noteOn (int note, juce::uint8 velocity);
        void noteOff (int note);
        void advance (int from, int to, juce::MidiBuffer& out, const Settings&, double stepSamples);
        int nextNote (const Settings&);

        double sampleRate = 44100.0;
        juce::MidiBuffer output;

        std::array<int, 128> held {};          // notes in press order
        int numHeld = 0;
        std::array<juce::uint8, 128> velocities {};

        int playing = -1;                      // currently sounding arp note
        int samplesToOff = 0;
        double samplesToStep = 0.0;
        int stepIndex = 0;
        bool wasOn = false;
        juce::Random rng;
    };
}

// Engine tests for Gravity:
//  1. Physics checks: held C4+E4 -> the 5th harmonic of C and the 4th harmonic of E
//     (14 cents apart in equal temperament) should be pulled together / pushed apart.
//  2. Sanity renders of every mode: no NaN/Inf, audible, silent after release.
//  3. Demo WAVs written to ./renders/ for listening.
#include "../Source/GravityEngine.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 256;
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
        if (! ok)
            ++failures;
    }

    struct Event
    {
        double time;
        juce::MidiMessage message;
    };

    // Renders `seconds` of audio, feeding events at their sample positions. `probe` is called after each block.
    juce::AudioBuffer<float> run (GravityEngine& engine, std::vector<Event> events, double seconds,
                                  std::function<void (double)> probe = {})
    {
        const int total = (int) (seconds * sampleRate);
        juce::AudioBuffer<float> out (2, total), block (2, blockSize);
        juce::MidiBuffer midi;

        for (int pos = 0; pos < total; pos += blockSize)
        {
            const int n = std::min (blockSize, total - pos);
            block.setSize (2, n, false, false, true);
            midi.clear();

            for (auto& e : events)
            {
                const int at = (int) (e.time * sampleRate);
                if (at >= pos && at < pos + n)
                    midi.addEvent (e.message, at - pos);
            }

            engine.process (block, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, block, ch, 0, n);

            if (probe)
                probe ((pos + n) / sampleRate);
        }
        return out;
    }

    std::vector<Event> chord (std::initializer_list<int> notes, float velocity, double on, double off)
    {
        std::vector<Event> e;
        for (int n : notes)
        {
            e.push_back ({ on,  juce::MidiMessage::noteOn (1, n, velocity) });
            e.push_back ({ off, juce::MidiMessage::noteOff (1, n) });
        }
        return e;
    }

    void writeWav (const juce::AudioBuffer<float>& buffer, const juce::String& name)
    {
        auto dir = juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
        dir.createDirectory();
        auto file = dir.getChildFile (name + ".wav");
        file.deleteFile();

        juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::OutputStream> stream = file.createOutputStream())
        {
            const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                 .withNumChannels (2)
                                                                 .withBitsPerSample (24);
            if (auto writer = wav.createWriterFor (stream, options))
                writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }
    }

    // Gap in semitones between harmonic 5 of C4 and harmonic 4 of E4 after holding the chord.
    float thirdGap (GravitySettings s, double holdSeconds)
    {
        GravityEngine engine;
        engine.prepare (sampleRate);
        engine.setSettings (s);
        run (engine, chord ({ 60, 64 }, 0.8f, 0.0, 10.0), holdSeconds);
        return engine.getPartialPitch (64, 4) - engine.getPartialPitch (60, 5);
    }
}

int main()
{
    GravitySettings base;
    base.mass = 0.3f;
    base.space = 0.0f;
    const float etGap = 28.0f - 12.0f * std::log2 (5.0f); // E4 h4 (88) minus C4 h5 (87.863) = 0.137 semitones

    std::printf ("Physics\n");
    {
        auto s = base; s.gravity = 0.0f;
        const float gap = thirdGap (s, 2.0);
        check (std::abs (gap - etGap) < 0.005f, juce::String::formatted ("Gravity 0: gap stays at ET %.4f (got %.4f)", etGap, gap));
    }
    {
        auto s = base; s.gravity = 1.0f;
        const float gap = thirdGap (s, 2.0);
        check (std::abs (gap) < 0.04f, juce::String::formatted ("Gravity 1: partials pulled together (gap %.4f)", gap));
    }
    {
        auto s = base; s.gravity = -1.0f;
        const float gap = thirdGap (s, 2.0);
        check (gap > etGap + 0.05f, juce::String::formatted ("Gravity -1 (repel): partials pushed apart (gap %.4f)", gap));
    }
    {
        auto s = base; s.gravity = 1.0f; s.sun = true;
        GravityEngine engine;
        engine.prepare (sampleRate);
        engine.setSettings (s);
        run (engine, chord ({ 60, 64 }, 0.8f, 0.0, 10.0), 2.0);
        const float cShift = (engine.getPartialPitch (60, 1) - 60.0f) * 100.0f;
        const float eShift = (engine.getPartialPitch (64, 1) - 64.0f) * 100.0f;
        // A pure major third (5:4) is 13.7 cents narrower than equal temperament.
        check (std::abs (cShift) < 0.01f && eShift < -9.0f && eShift > -16.0f,
               juce::String::formatted ("Sun: C anchored (%+.2f ct), E glides toward pure third -13.7 (%+.1f ct)", cShift, eShift));
    }
    {
        auto s = base; s.escape = true; s.mass = 0.0f;
        GravityEngine engine;
        engine.prepare (sampleRate);
        engine.setSettings (s);
        float peakRise = 0.0f;
        run (engine, chord ({ 48 }, 1.0f, 0.0, 1.0), 0.5,
             [&] (double) { peakRise = std::max (peakRise, engine.getPartialPitch (48, 16) - (48.0f + 48.0f)); });
        const float settled = engine.getPartialPitch (48, 16) - 96.0f;
        check (peakRise > 3.0f && std::abs (settled) < 0.5f,
               juce::String::formatted ("Escape: hard hit flings partial 16 up %.1f st, then returns (%.2f)", peakRise, settled));
    }
    {
        // Collapse: release G4 while C4 is held; its partials should fall into C's partials.
        auto s = base; s.gravity = 0.5f; s.collapse = true; s.mass = 0.6f;
        GravityEngine engine;
        engine.prepare (sampleRate);
        engine.setSettings (s);
        auto ev = chord ({ 60 }, 0.8f, 0.0, 10.0);
        auto g  = chord ({ 67 }, 0.8f, 0.0, 0.5);
        ev.insert (ev.end(), g.begin(), g.end());
        auto out = run (engine, ev, 3.0);
        check (out.getMagnitude (0, out.getNumSamples()) > 0.01f, "Collapse: renders with a released note falling into a held one");
    }

    std::printf ("Sanity renders (all modes, chord + bass)\n");
    struct Mode { const char* name; std::function<void (GravitySettings&)> apply; };
    const std::vector<Mode> modes {
        { "default",  [] (GravitySettings&) {} },
        { "repel",    [] (GravitySettings& s) { s.gravity = -1.0f; } },
        { "dist",     [] (GravitySettings& s) { s.dist = 0.8f; } },
        { "collapse", [] (GravitySettings& s) { s.collapse = true; } },
        { "sun",      [] (GravitySettings& s) { s.sun = true; } },
        { "escape",   [] (GravitySettings& s) { s.escape = true; } },
        { "all",      [] (GravitySettings& s) { s.collapse = s.sun = s.escape = true; s.dist = 1.0f; } },
    };

    for (auto& mode : modes)
    {
        for (float mass : { 0.0f, 1.0f })
        {
            GravitySettings s;
            s.gravity = 1.0f;
            s.space = 1.0f;
            s.mass = mass;
            mode.apply (s);

            GravityEngine engine;
            engine.prepare (sampleRate);
            engine.setSettings (s);

            auto ev = chord ({ 36, 60, 64, 67, 71, 74 }, 1.0f, 0.0, 2.0);
            const double tailStart = 2.0 + 4.0 * 1.4 + 3.0;  // longest release (4 s) to -80 dB, plus reverb tail
            auto out = run (engine, ev, tailStart + 0.2);

            bool finite = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < out.getNumSamples(); ++i)
                    finite &= std::isfinite (out.getSample (ch, i));

            // Early window: at Mass 0 the sustain level is zero (pure pluck).
            const float sustainRms = out.getRMSLevel (0, (int) (0.05 * sampleRate), (int) (0.2 * sampleRate));
            const float tailPeak   = out.getMagnitude (0, (int) (tailStart * sampleRate), (int) (0.2 * sampleRate));
            check (finite && sustainRms > 0.005f && tailPeak < 1.0e-3f,
                   juce::String::formatted ("%-8s mass %.0f: finite=%d sustainRMS=%.3f tail=%.5f",
                                            mode.name, mass, (int) finite, sustainRms, tailPeak));
        }
    }

    std::printf ("CPU: 16 held voices, 5 s (Intel i7-7700HQ baseline)\n");
    for (int variant = 0; variant < 4; ++variant)
    {
        GravitySettings s;
        s.mass    = 0.8f;
        s.gravity = (variant & 1) ? 1.0f : 0.0f;
        s.space   = (variant & 2) ? 1.0f : 0.0f;

        GravityEngine engine;
        engine.prepare (sampleRate);
        engine.setSettings (s);
        std::vector<Event> ev;
        for (int i = 0; i < 16; ++i)
            ev.push_back ({ 0.0, juce::MidiMessage::noteOn (1, 36 + i * 3, 0.9f) });

        const auto start = juce::Time::getMillisecondCounterHiRes();
        auto out = run (engine, ev, 5.0);
        const double ms = juce::Time::getMillisecondCounterHiRes() - start;
        std::printf ("  gravity %.0f space %.0f: %.1f%% of real time\n", s.gravity, s.space, ms / 50.0);
    }

    std::printf ("Polyphony stress: 40 overlapping notes with stealing\n");
    {
        GravityEngine engine;
        engine.prepare (sampleRate);
        GravitySettings s; s.gravity = 1.0f; s.mass = 0.8f;
        engine.setSettings (s);
        std::vector<Event> ev;
        for (int i = 0; i < 40; ++i)
            ev.push_back ({ i * 0.05, juce::MidiMessage::noteOn (1, 40 + (i * 7) % 40, 0.9f) });

        auto out = run (engine, ev, 5.0);
        check (std::isfinite (out.getMagnitude (0, out.getNumSamples())), "voice stealing stays finite");
    }

    std::printf ("Writing demos to renders/\n");
    {
        auto demo = [] (const char* name, GravitySettings s, std::vector<Event> ev, double seconds)
        {
            GravityEngine engine;
            engine.prepare (sampleRate);
            engine.setSettings (s);
            writeWav (run (engine, ev, seconds), name);
            std::printf ("  %s.wav\n", name);
        };

        auto concat = [] (std::vector<std::vector<Event>> parts)
        {
            std::vector<Event> all;
            for (auto& p : parts)
                all.insert (all.end(), p.begin(), p.end());
            return all;
        };

        GravitySettings pad; pad.gravity = 0.0f; pad.mass = 0.75f; pad.space = 0.4f;
        demo ("01_pad_gravity_off", pad, chord ({ 48, 60, 64, 67, 71 }, 0.7f, 0.0, 6.0), 9.0);
        pad.gravity = 1.0f;
        demo ("02_pad_gravity_max", pad, chord ({ 48, 60, 64, 67, 71 }, 0.7f, 0.0, 6.0), 9.0);
        pad.gravity = -1.0f;
        demo ("03_pad_repel", pad, chord ({ 48, 60, 64, 67, 71 }, 0.7f, 0.0, 6.0), 9.0);

        GravitySettings tune; tune.gravity = 1.0f; tune.mass = 0.6f; tune.space = 0.2f; tune.sun = true;
        demo ("04_sun_chord_glides_to_just", tune, chord ({ 48, 55, 64, 70 }, 0.8f, 0.0, 6.0), 8.0);

        GravitySettings sun; sun.gravity = 0.8f; sun.mass = 0.7f; sun.space = 0.8f; sun.sun = true;
        demo ("05_sun_orbit", sun, concat ({ chord ({ 36 }, 0.9f, 0.0, 8.0), chord ({ 63, 67, 70 }, 0.6f, 1.0, 7.0) }), 10.0);

        GravitySettings collapse; collapse.gravity = 0.6f; collapse.mass = 0.8f; collapse.space = 0.3f; collapse.collapse = true;
        demo ("06_collapse", collapse, concat ({ chord ({ 48, 55 }, 0.7f, 0.0, 7.0), chord ({ 62, 66, 69 }, 0.7f, 0.5, 2.5) }), 10.0);

        GravitySettings bass; bass.gravity = 0.4f; bass.mass = 0.05f; bass.space = 0.0f; bass.escape = true;
        std::vector<Event> riff;
        const int notes[] = { 36, 36, 39, 36, 43, 41, 39, 34 };
        for (int i = 0; i < 16; ++i)
        {
            const double t = i * 0.25;
            auto n = chord ({ notes[i % 8] }, i % 2 == 0 ? 1.0f : 0.55f, t, t + 0.2);
            riff.insert (riff.end(), n.begin(), n.end());
        }
        demo ("07_escape_bass", bass, riff, 4.5);
        bass.dist = 0.7f;
        demo ("07b_escape_bass_dist", bass, riff, 4.5);

        GravitySettings pluck; pluck.gravity = 0.7f; pluck.mass = 0.2f; pluck.space = 0.5f;
        std::vector<Event> arp;
        const int arpNotes[] = { 60, 64, 67, 72, 76, 72, 67, 64 };
        for (int i = 0; i < 24; ++i)
        {
            const double t = i * 0.15;
            auto n = chord ({ arpNotes[i % 8] }, 0.75f, t, t + 0.6);
            arp.insert (arp.end(), n.begin(), n.end());
        }
        demo ("08_keys_pluck", pluck, arp, 5.0);
    }

    std::printf (failures == 0 ? "\nALL PASS\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}

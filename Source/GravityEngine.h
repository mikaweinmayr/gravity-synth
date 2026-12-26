#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

struct GravitySettings
{
    float gravity = 0.5f;   // -1..1: > 0 partials of different notes attract, < 0 they repel
    float mass    = 0.4f;   // inertia + envelope: light = fast/plucky, heavy = slow/pad-like
    float space   = 0.3f;   // partials orbit in pitch and stereo, plus reverb

    bool sun      = false;  // lowest held note anchors; other notes glide as wholes into tune with it
    bool collapse = false;  // released notes fall into the partials of notes still held
    bool escape   = false;  // hard hits fling partials upwards
    float dist    = 0.0f;   // 0..1 saturation before the reverb
};

struct OrbitSnapshot;

// Additive synth where every note is a cloud of partials. Each partial is a particle in
// log-frequency space, sprung to its harmonic "home" and attracted by partials of other
// notes, so held chords drift, beat and lock into each other over time.
class GravityEngine
{
public:
    static constexpr int maxVoices   = 16;
    static constexpr int numSlots    = maxVoices + 4; // spare slots let stolen voices fade out
    static constexpr int numPartials = 32;

    void prepare (double sampleRate);
    void reset();
    void setSettings (const GravitySettings& s) { settings = s; }
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi);

    // Current pitch (MIDI semitones) of a 1-based harmonic of a held note, or NaN if not held.
    float getPartialPitch (int midiNote, int harmonic) const;

    // Copies every audible partial into `out` for the UI (audio thread, lock-free).
    void publish (OrbitSnapshot& out) const;

private:
    enum class State { Idle, Held, Sustained, Released, Stolen };

    struct Voice
    {
        State state = State::Idle;
        int note = 0;
        float velocity = 0.0f;
        juce::uint32 age = 0;
        float env = 0.0f;           // attack / release envelope
        bool attackDone = false;
        bool silent = true;         // every partial muted: skip rendering
        float X = 0.0f, V = 0.0f;   // rigid-body displacement and velocity (around a Sun)
        float rigidMass = 0.0f;     // sum of partial weights, for rigid-body motion

        std::array<float, numPartials> x {}, v {};          // displacement / velocity in semitones
        std::array<float, numPartials> home {};             // harmonic pitch + orbit, before displacement
        std::array<float, numPartials> pos {};              // current pitch in MIDI semitones
        std::array<float, numPartials> amp {};              // normalised spectral amplitude
        std::array<float, numPartials> massWeight {};       // gravitational weight from amplitude
        std::array<float, numPartials> decay {};            // per-partial decay envelope
        std::array<float, numPartials> orbitPhase {}, orbitRate {}, panOffset {};
        std::array<float, numPartials> targetL {}, targetR {}, rotPos {};

        // Phasor oscillators, read with SIMD loads.
        alignas (32) std::array<float, numPartials> re {}, im {}, rotRe {}, rotIm {};
        alignas (32) std::array<float, numPartials> gainL {}, gainR {}, incL {}, incR {};
    };

    struct Body
    {
        float pos;
        float weight;
        int voice;
    };

    // Values derived from the sliders, recomputed every control tick.
    struct Derived
    {
        float inertia, damping, G;
        float attack, decayTime, sustain, release;
        float omega, orbitSpeed, orbitDepth;
    };

    void handleMidi (const juce::MidiMessage& m);
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void releaseVoice (Voice& v);
    Voice& allocateVoice();
    static bool isHeld (const Voice& v) { return v.state == State::Held || v.state == State::Sustained; }
    static bool isMoving (const Voice& v) { return v.state != State::Idle && v.state != State::Stolen; }

    void controlTick();
    void updateDerived();
    void updateEnvelopes (float dt);
    void stepPhysics (float dt);
    void updateOscillators();
    void render (float* left, float* right, int start, int num);
    void applyEffects (juce::AudioBuffer<float>& buffer);

    float homePitch (const Voice& v, int k) const;
    int findSun() const;

    GravitySettings settings;
    Derived derived {};
    std::array<Voice, numSlots> voices;
    std::array<float, numPartials> harmonicSemis {};
    std::vector<Body> bodies, grid;   // gravity sources, and the same sorted into pitch cells
    std::vector<int> cellStart;
    std::vector<juce::dsp::SIMDRegister<float>> mixL, mixR;   // per-sample scratch for one chunk
    juce::Reverb reverb;
    float reverbSpace = -1.0f;   // space value the reverb parameters were last set for
    juce::Random random { 0x6a7f };

    double sampleRate = 44100.0;
    int tickSamples = 32;
    int samplesUntilTick = 0;
    juce::uint32 noteCounter = 0;
    float bendSemis = 0.0f;
    bool sustainPedal = false;
};

// Lock-free view of the engine for the UI: written by the audio thread once per block, read by
// the editor's timer. Values can tear between voices for one frame, which is invisible.
struct OrbitSnapshot
{
    struct Voice
    {
        std::atomic<int>   note { -1 };     // -1 = not sounding
        std::atomic<float> env { 0.0f };
        std::atomic<bool>  sun { false };
        std::array<std::atomic<float>, GravityEngine::numPartials> pitch {}, level {};
    };

    std::array<Voice, GravityEngine::numSlots> voices;
};

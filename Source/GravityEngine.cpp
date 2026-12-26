#include "GravityEngine.h"

namespace
{
    constexpr float twoPi        = juce::MathConstants<float>::twoPi;
    constexpr float halfPi       = juce::MathConstants<float>::halfPi;
    constexpr float captureWidth = 0.6f;               // semitones: width of each gravity well
    constexpr float searchRange  = 2.0f * captureWidth;
    constexpr float lockRange    = 0.4f;               // rigid notes only feel near-coincident partials
    constexpr float rigidSpring  = 0.3f;               // weak, so notes can travel all the way to pure tuning
    constexpr float spring       = 1.0f;               // pull of a partial back to its harmonic home
    constexpr float dampingRatio = 0.25f;              // < 1, so partials overshoot audibly
    constexpr float maxDisplace  = 36.0f;              // semitones
    constexpr float silence      = 1.0e-4f;            // -80 dB
    constexpr float collapseReach = 12.0f;             // semitones a released partial can fall

    // Spatial grid over pitch: cells are one gravity well wide, so a partial only feels
    // bodies in its own and the two adjacent cells.
    constexpr float gridMin  = -48.0f;
    constexpr float gridMax  = 200.0f;
    constexpr int   numCells = (int) ((gridMax - gridMin) / searchRange) + 1;

    int cellOf (float pos)
    {
        return juce::jlimit (0, numCells - 1, (int) ((pos - gridMin) / searchRange));
    }

    float lerpExp (float a, float b, float t) { return a * std::pow (b / a, t); }
}

void GravityEngine::prepare (double newSampleRate)
{
    sampleRate  = newSampleRate;
    tickSamples = juce::jmax (8, juce::roundToInt (sampleRate / 1500.0));

    for (int k = 0; k < numPartials; ++k)
        harmonicSemis[(size_t) k] = 12.0f * std::log2 ((float) (k + 1));

    reverb.setSampleRate (sampleRate);
    bodies.reserve ((size_t) (numSlots * numPartials));
    grid.resize ((size_t) (numSlots * numPartials));
    cellStart.resize ((size_t) numCells + 1);
    mixL.resize ((size_t) tickSamples);
    mixR.resize ((size_t) tickSamples);
    updateDerived();
    reset();
}

void GravityEngine::reset()
{
    for (auto& v : voices)
        v = Voice {};

    reverb.reset();
    samplesUntilTick = 0;
    bendSemis = 0.0f;
    sustainPedal = false;
}

//==============================================================================
void GravityEngine::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() == 0)
        return;

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;

    auto event = midi.cbegin();
    int pos = 0;

    while (pos < numSamples)
    {
        while (event != midi.cend() && (*event).samplePosition <= pos)
        {
            handleMidi ((*event).getMessage());
            ++event;
        }

        if (samplesUntilTick == 0)
        {
            controlTick();
            samplesUntilTick = tickSamples;
        }

        int next = numSamples;
        if (event != midi.cend())
            next = juce::jmin (next, (*event).samplePosition);

        const int n = juce::jmin (next - pos, samplesUntilTick);
        render (left, right, pos, n);
        pos += n;
        samplesUntilTick -= n;
    }

    applyEffects (buffer);
}

void GravityEngine::applyEffects (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    // Dist: tanh saturation with level compensation, faded in over the first quarter of the knob.
    // Chords that Gravity has pulled into pure tuning distort noticeably cleaner than detuned ones.
    if (settings.dist > 0.001f)
    {
        const float gain   = 1.0f + 24.0f * settings.dist * settings.dist;
        const float makeup = 0.5f / std::tanh (0.5f * gain);
        const float wet    = juce::jmin (1.0f, settings.dist * 4.0f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int s = 0; s < numSamples; ++s)
                data[s] += wet * (makeup * std::tanh (gain * data[s]) - data[s]);
        }
    }

    // Space: reverb grows with the same slider that widens the orbits.
    if (! juce::approximatelyEqual (settings.space, reverbSpace))
    {
        reverbSpace = settings.space;
        juce::Reverb::Parameters p;
        p.roomSize   = 0.55f + 0.4f * reverbSpace;
        p.damping    = 0.4f;
        p.wetLevel   = 0.2f * reverbSpace;   // juce::Reverb scales wet by 3 internally
        p.dryLevel   = 1.0f - 0.2f * reverbSpace;
        p.width      = 1.0f;
        reverb.setParameters (p);
    }

    if (reverbSpace > 0.0f)
    {
        if (numChannels > 1)
            reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
        else
            reverb.processMono (buffer.getWritePointer (0), numSamples);
    }

    // Gentle safety saturation: transparent at normal levels, rounds off big chords.
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer (ch);
        for (int s = 0; s < numSamples; ++s)
            data[s] = std::tanh (data[s]);
    }
}

void GravityEngine::render (float* left, float* right, int start, int num)
{
    // Each partial is a phasor rotated once per sample. The rotation is a serial dependency, so
    // partials are processed in SIMD groups and the samples of the chunk are summed per group.
    using Vec = juce::dsp::SIMDRegister<float>;
    constexpr size_t width = Vec::SIMDNumElements;
    static_assert (numPartials % width == 0);
    jassert (num <= (int) mixL.size());

    std::fill (mixL.begin(), mixL.begin() + num, Vec::expand (0.0f));
    std::fill (mixR.begin(), mixR.begin() + num, Vec::expand (0.0f));

    for (auto& v : voices)
    {
        if (v.state == State::Idle || v.silent)
            continue;

        for (size_t k = 0; k < (size_t) numPartials; k += width)
        {
            bool groupSilent = true;
            for (size_t j = k; j < k + width; ++j)
                groupSilent = groupSilent && v.gainL[j] == 0.0f && v.gainR[j] == 0.0f
                                          && v.incL[j] == 0.0f && v.incR[j] == 0.0f;
            if (groupSilent)
                continue;

            auto re = Vec::fromRawArray (v.re.data() + k);
            auto im = Vec::fromRawArray (v.im.data() + k);
            auto gl = Vec::fromRawArray (v.gainL.data() + k);
            auto gr = Vec::fromRawArray (v.gainR.data() + k);
            const auto cr = Vec::fromRawArray (v.rotRe.data() + k);
            const auto ci = Vec::fromRawArray (v.rotIm.data() + k);
            const auto il = Vec::fromRawArray (v.incL.data() + k);
            const auto ir = Vec::fromRawArray (v.incR.data() + k);

            for (int i = 0; i < num; ++i)
            {
                const auto nextRe = re * cr - im * ci;
                im = re * ci + im * cr;
                re = nextRe;
                mixL[(size_t) i] += im * gl;
                mixR[(size_t) i] += im * gr;
                gl += il;
                gr += ir;
            }

            re.copyToRawArray (v.re.data() + k);
            im.copyToRawArray (v.im.data() + k);
            gl.copyToRawArray (v.gainL.data() + k);
            gr.copyToRawArray (v.gainR.data() + k);
        }
    }

    for (int i = 0; i < num; ++i)
    {
        left[start + i]  += mixL[(size_t) i].sum();
        right[start + i] += mixR[(size_t) i].sum();
    }
}

//==============================================================================
void GravityEngine::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        bendSemis = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
    else if (m.isSustainPedalOn())
        sustainPedal = true;
    else if (m.isSustainPedalOff())
    {
        sustainPedal = false;
        for (auto& v : voices)
            if (v.state == State::Sustained)
                releaseVoice (v);
    }
    else if (m.isAllSoundOff())
        reset();
    else if (m.isAllNotesOff())
    {
        for (auto& v : voices)
            if (isHeld (v))
                releaseVoice (v);
    }
}

GravityEngine::Voice& GravityEngine::allocateVoice()
{
    int sounding = 0;
    for (auto& v : voices)
        if (isMoving (v))
            ++sounding;

    if (sounding >= maxVoices)
    {
        // Steal the oldest released voice, otherwise the oldest voice overall.
        Voice* victim = nullptr;
        for (auto& v : voices)
        {
            if (! isMoving (v))
                continue;

            const bool vReleased = v.state == State::Released;
            const bool victimReleased = victim != nullptr && victim->state == State::Released;

            if (victim == nullptr
                || (vReleased && ! victimReleased)
                || (vReleased == victimReleased && v.age < victim->age))
                victim = &v;
        }

        victim->state = State::Stolen; // fades out over a few ms instead of clicking
    }

    for (auto& v : voices)
        if (v.state == State::Idle)
            return v;

    // All spare slots are still fading: hard-reuse the oldest stolen voice.
    Voice* oldest = nullptr;
    for (auto& v : voices)
        if (v.state == State::Stolen && (oldest == nullptr || v.age < oldest->age))
            oldest = &v;

    jassert (oldest != nullptr);
    return *oldest;
}

void GravityEngine::noteOn (int note, float velocity)
{
    for (auto& v : voices)
        if (isHeld (v) && v.note == note)
            releaseVoice (v);

    updateDerived(); // settings may have changed since the last control tick

    Voice& v = allocateVoice();
    v = Voice {};
    v.state    = State::Held;
    v.note     = note;
    v.velocity = velocity;
    v.age      = ++noteCounter;

    // Velocity sets brightness: soft = mellow (steep rolloff), hard = brighter than a saw.
    const float rolloff = 2.2f - 1.4f * velocity;
    float sumSquares = 0.0f;
    for (size_t k = 0; k < (size_t) numPartials; ++k)
    {
        v.amp[k] = std::pow ((float) (k + 1), -rolloff);
        sumSquares += v.amp[k] * v.amp[k];
    }

    const float norm = 1.0f / std::sqrt (sumSquares);
    const float escapeAmount = settings.escape ? juce::square (juce::jlimit (0.0f, 1.0f, (velocity - 0.3f) / 0.7f)) : 0.0f;

    for (size_t k = 0; k < (size_t) numPartials; ++k)
    {
        v.massWeight[k] = std::sqrt (v.amp[k] / v.amp[0]);
        v.rigidMass += v.massWeight[k];
        v.amp[k] *= norm;
        v.decay[k] = 1.0f;
        v.re[k] = 1.0f;
        v.im[k] = 0.0f;
        v.rotPos[k] = std::numeric_limits<float>::quiet_NaN();
        v.orbitPhase[k] = random.nextFloat() * twoPi;
        v.orbitRate[k]  = 0.6f + 0.8f * random.nextFloat();
        v.panOffset[k]  = random.nextFloat() * twoPi;

        // Tiny offset breaks the symmetry of exactly coinciding partials (matters for Repel).
        v.x[k] = (random.nextFloat() - 0.5f) * 1.0e-3f;

        // Escape: fling partials upward, higher partials further. Scaled by the response speed so
        // the swoop height stays the same whether Mass is light (a zap) or heavy (a slow rise).
        const float height = 12.0f * escapeAmount * (0.3f + 0.7f * (float) k / (float) (numPartials - 1));
        v.v[k] = height * derived.omega;
    }
}

void GravityEngine::noteOff (int note)
{
    for (auto& v : voices)
    {
        if (v.state == State::Held && v.note == note)
        {
            if (sustainPedal)
                v.state = State::Sustained;
            else
                releaseVoice (v);
        }
    }
}

void GravityEngine::releaseVoice (Voice& v)
{
    v.state = State::Released;
}

//==============================================================================
void GravityEngine::controlTick()
{
    updateDerived();

    const float dt = (float) tickSamples / (float) sampleRate;
    updateEnvelopes (dt);
    stepPhysics (dt);
    updateOscillators();
}

void GravityEngine::updateDerived()
{
    const float mass = settings.mass;

    // Mass shapes both the physics and the envelope, so one slider moves from bass/pluck to pad.
    auto& d = derived;
    d.omega      = twoPi * lerpExp (8.0f, 0.12f, mass);   // response speed of the partials
    d.inertia    = spring / (d.omega * d.omega);
    d.G          = 40.0f * std::pow (std::abs (settings.gravity), 1.5f);
    d.damping    = 2.0f * dampingRatio * std::sqrt ((spring + 0.25f * d.G) * d.inertia);
    d.attack     = lerpExp (0.002f, 1.5f, mass * mass);
    d.decayTime  = lerpExp (0.25f, 8.0f, mass);
    d.sustain    = 0.85f * std::sqrt (mass);
    d.release    = lerpExp (0.04f, 4.0f, mass);
    d.orbitSpeed = 0.15f + 4.0f * juce::square (settings.space);
    d.orbitDepth = 0.15f * std::pow (settings.space, 1.5f);
}

void GravityEngine::updateEnvelopes (float dt)
{
    const auto& d = derived;
    const float releaseCoeff = std::exp (-dt * 6.9f / d.release);   // -60 dB after `release` seconds
    const float stolenCoeff  = std::exp (-dt / 0.003f);

    // Higher partials decay faster when Mass is light, which gives plucks their shape.
    std::array<float, numPartials> decayCoeff;
    for (size_t k = 0; k < (size_t) numPartials; ++k)
        decayCoeff[k] = std::exp (-dt * (1.0f + 0.25f * (float) k * (1.0f - settings.mass)) / d.decayTime);

    for (auto& v : voices)
    {
        switch (v.state)
        {
            case State::Idle:
                continue;

            case State::Held:
            case State::Sustained:
                if (! v.attackDone)
                {
                    v.env += dt / d.attack;
                    if (v.env >= 1.0f)
                    {
                        v.env = 1.0f;
                        v.attackDone = true;
                    }
                }
                break;

            case State::Released: v.env *= releaseCoeff; break;
            case State::Stolen:   v.env *= stolenCoeff;  break;
        }

        for (size_t k = 0; k < (size_t) numPartials; ++k)
            v.decay[k] = d.sustain + (v.decay[k] - d.sustain) * decayCoeff[k];

        if ((v.state == State::Released || v.state == State::Stolen) && v.env < silence)
            v = Voice {};
    }
}

float GravityEngine::homePitch (const Voice& v, int k) const
{
    const auto kk = (size_t) k;
    const float base = (float) v.note + bendSemis + harmonicSemis[kk];
    if (derived.orbitDepth <= 0.0f)
        return base;

    const float depth = derived.orbitDepth * (0.3f + 0.7f * (float) k / (float) (numPartials - 1));
    return base + depth * std::sin (v.orbitPhase[kk]);
}

int GravityEngine::findSun() const
{
    int sun = -1;
    for (int i = 0; i < numSlots; ++i)
    {
        const auto& v = voices[(size_t) i];
        if (isHeld (v) && (sun < 0 || v.note < voices[(size_t) sun].note))
            sun = i;
    }
    return sun;
}

void GravityEngine::stepPhysics (float dt)
{
    const auto& d = derived;
    const int sunIndex = settings.sun ? findSun() : -1;
    const float sign = settings.gravity < 0.0f ? -1.0f : 1.0f;   // left half of the slider repels

    // 1. Advance orbits, update positions, and collect every partial that exerts gravity.
    bodies.clear();
    for (int i = 0; i < numSlots; ++i)
    {
        auto& v = voices[(size_t) i];
        if (! isMoving (v))
            continue;

        const bool isSource = settings.sun ? (i == sunIndex)
                                           : (isHeld (v) || (v.state == State::Released && ! settings.collapse));

        for (int k = 0; k < numPartials; ++k)
        {
            const auto kk = (size_t) k;
            v.orbitPhase[kk] += twoPi * v.orbitRate[kk] * d.orbitSpeed * dt;
            if (v.orbitPhase[kk] >= twoPi)
                v.orbitPhase[kk] -= twoPi;

            v.home[kk] = homePitch (v, k);
            v.pos[kk]  = v.home[kk] + v.X + v.x[kk];

            if (isSource)
            {
                const float w = v.massWeight[kk] * v.env * v.decay[kk];
                if (w > 1.0e-3f)
                    bodies.push_back ({ v.pos[kk], w, i });
            }
        }
    }

    // Counting sort of the bodies into grid cells: O(n), no comparisons.
    std::fill (cellStart.begin(), cellStart.end(), 0);
    for (auto& b : bodies)
        ++cellStart[(size_t) cellOf (b.pos) + 1];
    for (size_t c = 1; c < cellStart.size(); ++c)
        cellStart[c] += cellStart[c - 1];
    {
        auto fill = cellStart;
        for (auto& b : bodies)
            grid[(size_t) fill[(size_t) cellOf (b.pos)]++] = b;
    }

    auto cellBegin = [this] (int c) { return grid.data() + cellStart[(size_t) c]; };
    auto cellEnd   = [this] (int c) { return grid.data() + cellStart[(size_t) c + 1]; };

    // 2. Integrate (semi-implicit Euler).
    for (int i = 0; i < numSlots; ++i)
    {
        auto& v = voices[(size_t) i];
        if (! isMoving (v))
            continue;

        if (i == sunIndex)
        {
            // The sun is fixed in place.
            v.x.fill (0.0f);
            v.v.fill (0.0f);
            v.X = v.V = 0.0f;
            continue;
        }

        const bool collapsing = settings.collapse && v.state == State::Released;
        // Around a Sun, notes move as rigid bodies so whole notes glide into pure tuning with it.
        const bool rigid = settings.sun && ! collapsing;
        float rigidForce = 0.0f;

        for (size_t k = 0; k < (size_t) numPartials; ++k)
        {
            const float p = v.pos[k];
            float force = 0.0f;

            if (collapsing)
            {
                // Fall into the nearest partial of a note that is still held; with nothing to
                // fall into, sink downward over the release time like a dying star.
                // Search rings of cells outward until no closer body can exist.
                const int home = cellOf (p);
                const Body* nearest = nullptr;
                float best = collapseReach;

                for (int ring = 0; (float) (ring - 1) * searchRange < best; ++ring)
                {
                    for (int c : { home - ring, home + ring })
                    {
                        if (c < 0 || c >= numCells || (ring == 0 && c != home))
                            continue;

                        for (auto* b = cellBegin (c); b != cellEnd (c); ++b)
                        {
                            const float dist = std::abs (b->pos - p);
                            if (b->voice != i && dist < best)
                            {
                                best = dist;
                                nearest = b;
                            }
                        }

                        if (ring == 0)
                            break;
                    }
                }

                if (nearest != nullptr)
                    force = spring * (2.0f + 10.0f * std::abs (settings.gravity)) * (nearest->pos - p);
                else
                    force = -24.0f / (d.release * d.release) * d.inertia;
            }
            else if (d.G > 0.0f)
            {
                // Rigid notes listen only to near-coincident partials: their pull
                // is what tunes an interval. Wider near-misses would just bias the whole note.
                const float range = rigid ? lockRange : searchRange;
                const int home = cellOf (p);
                for (int c = juce::jmax (0, home - 1); c <= juce::jmin (numCells - 1, home + 1); ++c)
                {
                    for (auto* b = cellBegin (c); b != cellEnd (c); ++b)
                    {
                        // Bell-shaped well (compact polynomial, cheaper than a Gaussian): zero force when
                        // partials coincide, strongest a little apart, fading out at `range`.
                        const float dist = b->pos - p;
                        const float r = dist / range;
                        if (b->voice == i || r * r >= 1.0f)
                            continue;

                        const float bell = 1.0f - r * r;
                        force += b->weight * dist * bell * bell;
                    }
                }
                force *= sign * d.G;
            }

            if (rigid)
            {
                rigidForce += force;
                force = 0.0f;
            }

            const float springForce = collapsing ? 0.0f : -spring * v.x[k];
            v.v[k] += dt * (force + springForce - d.damping * v.v[k]) / d.inertia;
            v.x[k] = juce::jlimit (-maxDisplace, maxDisplace, v.x[k] + dt * v.v[k]);
        }

        if (rigid)
        {
            // The whole note is one body: spring, inertia and damping scale with its total mass,
            // so the summed partial forces move it like the average pull of its partials.
            v.V += dt * (rigidForce / v.rigidMass - rigidSpring * v.X - d.damping * v.V) / d.inertia;
            v.X = juce::jlimit (-maxDisplace, maxDisplace, v.X + dt * v.V);
        }
        else
        {
            // Let any leftover rigid displacement relax when Sun is switched off.
            v.V += dt * (-spring * v.X - d.damping * v.V) / d.inertia;
            v.X += dt * v.V;
        }
    }
}

void GravityEngine::updateOscillators()
{
    const float nyquistLimit = 0.45f * (float) sampleRate;
    const float fadeWidth    = 0.05f * (float) sampleRate;
    const float invTick      = 1.0f / (float) tickSamples;
    const int sunIndex       = settings.sun ? findSun() : -1;

    for (int i = 0; i < numSlots; ++i)
    {
        auto& v = voices[(size_t) i];
        if (v.state == State::Idle)
            continue;

        const float voiceGain = 0.2f * (0.4f + 0.6f * v.velocity) * v.env;
        const float panAmount = (i == sunIndex) ? 0.0f : 0.9f * settings.space;
        const float centre    = std::sqrt (0.5f);
        bool silent = true;

        for (int k = 0; k < numPartials; ++k)
        {
            const auto kk = (size_t) k;
            v.pos[kk] = v.home[kk] + v.X + v.x[kk];
            const float hz = 440.0f * std::exp2 ((v.pos[kk] - 69.0f) / 12.0f);

            float gain = voiceGain * v.amp[kk] * v.decay[kk];
            gain *= juce::jlimit (0.0f, 1.0f, (nyquistLimit - hz) / fadeWidth);
            if (hz < 15.0f)
                gain = 0.0f;

            if (! (std::abs (v.pos[kk] - v.rotPos[kk]) < 1.0e-6f))   // trig only for partials that moved (or NaN = new)
            {
                const float w = twoPi * juce::jmin (hz, nyquistLimit) / (float) sampleRate;
                v.rotRe[kk] = std::cos (w);
                v.rotIm[kk] = std::sin (w);
                v.rotPos[kk] = v.pos[kk];
            }

            // Keep the phasor on the unit circle despite float rounding.
            const float mag = std::sqrt (v.re[kk] * v.re[kk] + v.im[kk] * v.im[kk]);
            if (mag > 0.0f)
            {
                v.re[kk] /= mag;
                v.im[kk] /= mag;
            }

            // Equal-power pan, orbiting with the partial.
            float panL = centre, panR = centre;
            if (panAmount > 0.0f)
            {
                const float pan   = panAmount * std::sin (v.orbitPhase[kk] + v.panOffset[kk]);
                const float angle = (pan + 1.0f) * 0.5f * halfPi;
                panL = std::cos (angle);
                panR = std::sin (angle);
            }

            v.gainL[kk] = v.targetL[kk];
            v.gainR[kk] = v.targetR[kk];
            v.targetL[kk] = gain * panL;
            v.targetR[kk] = gain * panR;
            v.incL[kk] = (v.targetL[kk] - v.gainL[kk]) * invTick;
            v.incR[kk] = (v.targetR[kk] - v.gainR[kk]) * invTick;
            silent = silent && gain == 0.0f && v.gainL[kk] == 0.0f && v.gainR[kk] == 0.0f;
        }

        v.silent = silent;
    }
}

float GravityEngine::getPartialPitch (int midiNote, int harmonic) const
{
    const Voice* newest = nullptr;
    for (auto& v : voices)
        if (isHeld (v) && v.note == midiNote && (newest == nullptr || v.age > newest->age))
            newest = &v;

    if (newest == nullptr || harmonic < 1 || harmonic > numPartials)
        return std::numeric_limits<float>::quiet_NaN();

    return newest->pos[(size_t) (harmonic - 1)];
}

void GravityEngine::publish (OrbitSnapshot& out) const
{
    const int sunIndex = settings.sun ? findSun() : -1;

    for (int i = 0; i < numSlots; ++i)
    {
        const auto& v = voices[(size_t) i];
        auto& o = out.voices[(size_t) i];

        if (! isMoving (v))
        {
            o.note.store (-1, std::memory_order_relaxed);
            continue;
        }

        const float loudness = (0.4f + 0.6f * v.velocity) * v.env;
        for (size_t k = 0; k < (size_t) numPartials; ++k)
        {
            o.pitch[k].store (v.pos[k], std::memory_order_relaxed);
            o.level[k].store (v.amp[k] * v.decay[k] * loudness, std::memory_order_relaxed);
        }

        o.env.store (v.env, std::memory_order_relaxed);
        o.sun.store (i == sunIndex, std::memory_order_relaxed);
        o.note.store (v.note, std::memory_order_release);
    }
}

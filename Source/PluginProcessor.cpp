#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;
constexpr float kScopeSpan = 0.55f; // seconds shown by the oscilloscope

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }

// Each style gives the oscillator a different harmonic character on top of the knob values.
constexpr float kStyleShape[4] = { 0.0f, 0.2f, 0.55f, 0.9f };

enum class Kind { Plain, Percent, Ms, Hz, Db, Semi, Bipolar };

struct PresetValue { const char* id; float v; };
const std::vector<std::vector<PresetValue>>& presets()
{
    static const std::vector<std::vector<PresetValue>> list = {
        // 0: 808 / SUB
        { {"start",140},{"end",42},{"pitchDecay",55},{"decay",1400},{"body",0.9f},{"click",0.08f},{"noise",0},{"sub",0.45f},
          {"texture",0},{"attack",0},{"sustain",0.35f},{"punch",0.4f},{"glue",0.2f},{"crush",0},{"recovery",0.5f},
          {"distType",0},{"drive",6},{"bits",0},{"tone",0.45f},{"lowCut",22},{"highCut",12000} },
        // 1: TECHNO
        { {"start",220},{"end",50},{"pitchDecay",38},{"decay",380},{"body",0.85f},{"click",0.22f},{"noise",0.03f},{"sub",0.25f},
          {"texture",0},{"attack",0.2f},{"sustain",0},{"punch",0.35f},{"glue",0.35f},{"crush",0},{"recovery",0.4f},
          {"distType",0},{"drive",8},{"bits",0},{"tone",0.5f},{"lowCut",30},{"highCut",16000} },
        // 2: TEKNO / TRIBE (hardtek, tribe, frenchcore-style long distorted kick)
        { {"start",450},{"end",48},{"pitchDecay",70},{"decay",520},{"body",1.0f},{"click",0.25f},{"noise",0.06f},{"sub",0.2f},
          {"texture",0.25f},{"attack",0.3f},{"sustain",0.2f},{"punch",0.3f},{"glue",0.5f},{"crush",0.3f},{"recovery",0.35f},
          {"distType",1},{"drive",22},{"bits",0},{"tone",0.55f},{"lowCut",35},{"highCut",15000} },
        // 3: HARD / INDUSTRIAL (gabber / hardcore)
        { {"start",700},{"end",55},{"pitchDecay",45},{"decay",650},{"body",1.0f},{"click",0.35f},{"noise",0.15f},{"sub",0.2f},
          {"texture",0.5f},{"attack",0.4f},{"sustain",0.3f},{"punch",0.25f},{"glue",0.6f},{"crush",0.5f},{"recovery",0.3f},
          {"distType",2},{"drive",28},{"bits",0.15f},{"tone",0.6f},{"lowCut",40},{"highCut",14000} },
    };
    return list;
}
} // namespace

// ---------------------------------------------------------------- Biquad
void Biquad::set(double B0, double B1, double B2, double A0, double A1, double A2) noexcept
{
    b0 = (float)(B0 / A0); b1 = (float)(B1 / A0); b2 = (float)(B2 / A0);
    a1 = (float)(A1 / A0); a2 = (float)(A2 / A0);
}
void Biquad::setLowPass(double fs, double f, double q) noexcept
{
    f = juce::jlimit(10.0, fs * 0.45, f);
    const double w = twoPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
    set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::setHighPass(double fs, double f, double q) noexcept
{
    f = juce::jlimit(5.0, fs * 0.45, f);
    const double w = twoPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
    set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::setHighShelf(double fs, double f, double gainDb) noexcept
{
    const double A = std::pow(10.0, gainDb / 40.0), w = twoPi * f / fs, c = std::cos(w);
    const double al = std::sin(w) / 2.0 * std::sqrt(2.0), sA = 2.0 * std::sqrt(A) * al;
    set(A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
        (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
}

// ---------------------------------------------------------------- Processor
const char* KickLabAudioProcessor::styleName(int i)
{
    static const char* n[] = { "808 / SUB", "TECHNO", "TEKNO / TRIBE", "HARD / INDUSTRIAL" };
    return n[juce::jlimit(0, 3, i)];
}

KickLabAudioProcessor::KickLabAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "KICKLAB_STATE", createParameterLayout())
{
    formatManager.registerBasicFormats();
    auto g = [this](const char* id) { return parameters.getRawParameterValue(id); };
    p = { g("style"), g("keytrack"), g("tune"), g("start"), g("end"), g("pitchDecay"), g("decay"), g("body"), g("click"),
          g("noise"), g("sub"), g("texture"), g("sampleMix"), g("attack"), g("sustain"), g("punch"), g("glue"), g("crush"),
          g("recovery"), g("distType"), g("drive"), g("bits"), g("tone"), g("lowCut"), g("highCut"), g("stereo"),
          g("output"), g("limit"), g("ceiling") };
}

juce::AudioProcessorValueTreeState::ParameterLayout KickLabAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;

    auto knob = [&v](const char* id, const char* name, float lo, float hi, float def, Kind kind, float skew = 1.0f)
    {
        auto attrs = AudioParameterFloatAttributes()
            .withStringFromValueFunction([kind](float x, int) -> String
            {
                switch (kind)
                {
                    case Kind::Percent: return String(roundToInt(x * 100.0f)) + " %";
                    case Kind::Bipolar: return String(roundToInt(x * 100.0f)) + " %";
                    case Kind::Ms:      return x >= 1000.0f ? String(x / 1000.0f, 2) + " s" : String(roundToInt(x)) + " ms";
                    case Kind::Hz:      return x >= 1000.0f ? String(x / 1000.0f, 1) + " kHz" : String(roundToInt(x)) + " Hz";
                    case Kind::Db:      return String(x, 1) + " dB";
                    case Kind::Semi:    return String(x, 1) + " st";
                    default:            return String(x, 2);
                }
            })
            .withValueFromStringFunction([kind](const String& s) -> float
            {
                auto t = s.trim();
                float x = t.getFloatValue();
                if (kind == Kind::Percent || kind == Kind::Bipolar) return x / 100.0f;
                if (kind == Kind::Ms && t.containsIgnoreCase("s") && !t.containsIgnoreCase("ms")) return x * 1000.0f;
                if (kind == Kind::Hz && t.containsIgnoreCase("k")) return x * 1000.0f;
                return x;
            });
        NormalisableRange<float> r(lo, hi, 0.0f);
        if (skew != 1.0f) r.setSkewForCentre(lo + (hi - lo) * skew);
        v.push_back(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, r, def, attrs));
    };
    auto choice = [&v](const char* id, const char* name, StringArray c, int def)
    { v.push_back(std::make_unique<AudioParameterChoice>(ParameterID { id, 1 }, name, c, def)); };
    auto toggle = [&v](const char* id, const char* name, bool def)
    { v.push_back(std::make_unique<AudioParameterBool>(ParameterID { id, 1 }, name, def)); };

    choice("style", "Kick Style", { "808 / SUB", "TECHNO", "TEKNO / TRIBE", "HARD / INDUSTRIAL" }, 1);
    toggle("keytrack", "Key Track", false);
    // Generator (skew parameter = value at the knob's centre position)
    knob("tune",       "Tune",        -24,  24,   0,   Kind::Semi);
    knob("start",      "Start Pitch",  40, 1200, 220,  Kind::Hz, 0.12f);
    knob("end",        "End Pitch",    25,  220,  50,  Kind::Hz, 0.25f);
    knob("pitchDecay", "Pitch Drop",    5,  500,  38,  Kind::Ms, 0.12f);
    knob("decay",      "Decay",        50, 2500, 380,  Kind::Ms, 0.2f);
    knob("body",       "Body",          0,    1, 0.85f, Kind::Percent);
    knob("click",      "Click",         0,    1, 0.22f, Kind::Percent);
    knob("noise",      "Noise",         0,    1, 0.03f, Kind::Percent);
    knob("sub",        "Sub",           0,    1, 0.25f, Kind::Percent);
    knob("texture",    "Texture (FM Grit)", 0, 1, 0,   Kind::Percent);
    knob("sampleMix",  "Sample Mix",    0,    1,  0,   Kind::Percent);
    // Transient + dynamics
    knob("attack",     "Attack",       -1,    1, 0.2f, Kind::Bipolar);
    knob("sustain",    "Sustain",      -1,    1,  0,   Kind::Bipolar);
    knob("punch",      "Punch",         0,    1, 0.35f, Kind::Percent);
    knob("glue",       "Glue",          0,    1, 0.35f, Kind::Percent);
    knob("crush",      "Crush",         0,    1,  0,   Kind::Percent);
    knob("recovery",   "Recovery",      0,    1, 0.4f, Kind::Percent);
    // Destruction / tone / output
    choice("distType", "Distortion", { "SOFT", "HARD", "FOLD", "DIGITAL" }, 0);
    knob("drive",      "Drive",         0,   36,  8,   Kind::Db);
    knob("bits",       "Bitcrush",      0,    1,  0,   Kind::Percent);
    knob("tone",       "Tone",          0,    1, 0.5f, Kind::Percent);
    knob("lowCut",     "Low Cut",      20,  180, 30,   Kind::Hz, 0.25f);
    knob("highCut",    "High Cut",   1500,20000,16000, Kind::Hz, 0.45f);
    knob("stereo",     "Stereo",        0,    1,  0,   Kind::Percent);
    knob("output",     "Output",      -24,   12,  0,   Kind::Db);
    toggle("limit",    "Safe Ceiling", true);
    knob("ceiling",    "Ceiling",     -12,    0, -0.3f, Kind::Db);
    return { v.begin(), v.end() };
}

void KickLabAudioProcessor::applyPreset(int idx)
{
    idx = juce::jlimit(0, 3, idx);
    auto set = [this](const char* id, float val)
    {
        if (auto* prm = parameters.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(val));
    };
    set("style", (float)idx);
    for (auto& kv : presets()[(size_t)idx]) set(kv.id, kv.v);
}

bool KickLabAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KickLabAudioProcessor::prepareToPlay(double sr, int maxBlock)
{
    fs = sr;
    maxChunk = juce::jmax(64, maxBlock);
    oversampler.initProcessing((size_t)maxChunk);
    oversampler.reset();
    setLatencySamples((int)std::ceil(oversampler.getLatencyInSamples()) + kLookDelay);
    dry.assign((size_t)maxChunk, 0.0f);
    widthDelay.assign(256, 0.0f); widthPos = 0; widthLp = 0;
    driveSmooth.reset(sr * 4.0, 0.02); driveSmooth.setCurrentAndTargetValue(1.0f);
    outSmooth.reset(sr * 4.0, 0.02);   outSmooth.setCurrentAndTargetValue(1.0f);
    lowCutF.reset(); highCutF.reset(); toneF.reset();
    delayL.fill(0.0f); delayR.fill(0.0f); aRing.fill(1.0f); gmRing.fill(1.0f); lookPos = 0;
    std::fill(&tpHist[0][0], &tpHist[0][0] + 2 * kTaps, 0.0f);
    for (int ph = 0; ph < kPhases; ++ph)  // Hann-windowed sinc at fractional positions 1/8 ... 7/8
        for (int j = 0; j < kTaps; ++j)
        {
            const double u = (double)(j - (kHalf - 1)) - (ph + 1) / (double)(kPhases + 1);
            const double sinc = std::abs(u) < 1e-9 ? 1.0 : std::sin(juce::MathConstants<double>::pi * u) / (juce::MathConstants<double>::pi * u);
            tpCoef[ph][j] = (float)(sinc * 0.5 * (1.0 + std::cos(juce::MathConstants<double>::pi * u / (double)kHalf)));
        }
    dcX = dcY = compEnv = 0;
    active = false; env = 0; samplePlaying = false;
    scopeRing.fill(0.0f); fftRing.fill(0.0f);
}

void KickLabAudioProcessor::trigger(float velocity, int note)
{
    env = 1.0f; pitchEnv = 1.0f; clickEnv = 1.0f; atkEnv = 1.0f; slowEnv = 1.0f;
    phase = subPhase = fmPhase = 0.0; age = 0; samplePos = 0.0;
    velGain = 0.55f + 0.45f * juce::jlimit(0.0f, 1.0f, velocity);
    keyRatio = p.keytrack->load() > 0.5f ? std::pow(2.0f, (float)(note - 60) / 12.0f) : 1.0f;
    samplePlaying = activeSample && !activeSample->data.empty();
    active = true;
    triggerCount.fetch_add(1);
}

void KickLabAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = buffer.getNumChannels();
    buffer.clear();

    if (hasPending.load())
    {
        const juce::SpinLock::ScopedTryLockType l(pendingLock);
        if (l.isLocked()) { std::swap(activeSample, pendingSample); hasPending.store(false); samplePlaying = false; }
    }

    auto it = midi.begin();
    const auto end = midi.end();
    float* L = buffer.getWritePointer(0);
    float* R = chans > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0);

    for (int start = 0; start < n; start += maxChunk)
        processChunk(L, chans > 1 ? R : nullptr, start, juce::jmin(maxChunk, n - start), it, end);
}

void KickLabAudioProcessor::processChunk(float* left, float* right, int start, int count,
                                         juce::MidiBufferIterator& it, const juce::MidiBufferIterator& midiEnd)
{
    // ---- read parameters once per chunk
    const float tuneRatio = std::pow(2.0f, p.tune->load() / 12.0f);
    const float startHz = p.start->load(), endHz = p.end->load();
    const float bodyAmt = p.body->load(), subAmt = p.sub->load(), clickAmt = p.click->load();
    const float noiseAmt = p.noise->load(), texAmt = p.texture->load(), mix = p.sampleMix->load();
    const float atk = p.attack->load(), sus = p.sustain->load(), bits = p.bits->load();
    const int style = juce::jlimit(0, 3, (int)p.style->load());
    const float shape = kStyleShape[style];
    const float fsf = (float)fs;
    // decay = time to reach -60 dB
    const float envCoef   = std::exp(-6.9078f / (juce::jmax(0.02f, p.decay->load() * 0.001f) * fsf));
    const float pitchCoef = std::exp(-1.0f / (juce::jmax(0.002f, p.pitchDecay->load() * 0.001f) * fsf));
    const float clickCoef = std::exp(-1.0f / (0.0025f * fsf));
    const float atkCoef   = std::exp(-1.0f / (0.012f * fsf));
    const float slowCoef  = std::exp(-1.0f / (0.040f * fsf));
    const float rampSamples = 0.0004f * fsf;
    const int   holdPeriod = bits > 0.001f ? 1 + (int)(bits * 14.0f) : 1;
    const float levels = bits > 0.001f ? std::pow(2.0f, juce::jmap(bits, 0.0f, 1.0f, 15.0f, 2.0f)) : 0.0f;
    const double sampleRatio = activeSample ? (activeSample->sampleRate / fs) * tuneRatio : 1.0;

    if (start == 0 && fireRequest.exchange(false)) trigger(0.9f, 60);

    // ---- 1) synth + sample layer at base rate
    for (int i = 0; i < count; ++i)
    {
        while (it != midiEnd && (*it).samplePosition <= start + i)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn()) trigger(m.getFloatVelocity(), m.getNoteNumber());
            ++it;
        }
        if (!active) { dry[(size_t)i] = 0.0f; continue; }

        const float pitch = (endHz + (startHz - endHz) * pitchEnv) * tuneRatio * keyRatio;
        const double inc = twoPi * pitch / fs;
        phase += inc;    if (phase > twoPi) phase -= twoPi;
        subPhase += inc * 0.5; if (subPhase > twoPi) subPhase -= twoPi;
        fmPhase += inc * 2.37; if (fmPhase > twoPi) fmPhase -= twoPi;

        const float ramp = juce::jmin(1.0f, (float)age / rampSamples);
        float body = std::sin((float)phase + texAmt * 6.0f * env * std::sin((float)fmPhase));
        if (shape > 0.0f) { const float k = 1.0f + shape * 3.0f; body = std::tanh(body * k) / std::tanh(k); }

        const float nz = rng.nextFloat() * 2.0f - 1.0f;
        noiseLp += 0.45f * (nz - noiseLp);
        const float clickSig = (nz * 0.6f + std::sin((float)(twoPi * 1800.0 * age / fs)) * 0.4f) * clickEnv * clickAmt * 0.8f;

        float synth = body * bodyAmt * env * ramp + std::sin((float)subPhase) * subAmt * env * ramp * 0.8f
                    + clickSig + noiseLp * noiseAmt * env * 0.25f;

        float smp = 0.0f;
        if (samplePlaying && activeSample)
        {
            const auto& d = activeSample->data;
            const int i0 = (int)samplePos;
            if (i0 + 1 < (int)d.size())
            {
                const float fr = (float)(samplePos - i0);
                smp = d[(size_t)i0] + (d[(size_t)i0 + 1] - d[(size_t)i0]) * fr;
                samplePos += sampleRatio;
            }
            else samplePlaying = false;
        }

        float x = (synth * (1.0f - mix) + smp * mix) * velGain;

        // transient shaping (time-since-trigger based)
        const float aGain = 1.0f + atk * (atk > 0 ? 2.0f : 0.9f) * atkEnv;
        const float sGain = 1.0f + sus * (sus > 0 ? 1.0f : 0.8f) * (1.0f - slowEnv);
        x *= aGain * sGain;

        // bit / rate reduction
        if (levels > 0.0f)
        {
            if (holdCounter <= 0) { holdValue = std::round(juce::jlimit(-1.0f, 1.0f, x) * levels) / levels; holdCounter = holdPeriod; }
            --holdCounter; x = holdValue;
        }
        dry[(size_t)i] = x;

        env *= envCoef; pitchEnv *= pitchCoef; clickEnv *= clickCoef; atkEnv *= atkCoef; slowEnv *= slowCoef;
        ++age;
        if (env < 1.0e-6f && !samplePlaying && clickEnv < 1.0e-4f) { active = false; env = 0; }
    }

    // ---- 2) distortion -> compressor -> EQ -> ceiling, all at 4x sample rate
    const double fs4 = fs * 4.0;
    const int dist = (int)p.distType->load();
    driveSmooth.setTargetValue(dbToGain(p.drive->load()));
    outSmooth.setTargetValue(dbToGain(p.output->load()));
    const float glue = p.glue->load(), crush = p.crush->load();
    const float thrDb = -(glue * 20.0f + crush * 14.0f);
    const float ratio = 1.0f + glue * 3.0f + crush * 16.0f;
    const bool compOn = (glue + crush) > 0.001f;
    const float attackMs = juce::jmap(p.punch->load(), 0.3f, 30.0f);
    const float releaseMs = juce::jmap(p.recovery->load(), 30.0f, 400.0f);
    const float aC = std::exp(-1.0f / (attackMs * 0.001f * (float)fs4));
    const float rC = std::exp(-1.0f / (releaseMs * 0.001f * (float)fs4));
    const float makeup = dbToGain(0.5f * -thrDb * (1.0f - 1.0f / ratio));
    const float knee = 6.0f;
    const bool limitOn = p.limit->load() > 0.5f;
    const float ceil = dbToGain(p.ceiling->load());
    const float kneeLevel = ceil * 0.85f;
    const float dcR = 1.0f - (float)(twoPi * 8.0 / fs4);
    lowCutF.setHighPass(fs4, p.lowCut->load());
    highCutF.setLowPass(fs4, p.highCut->load());
    toneF.setHighShelf(fs4, 3000.0, juce::jmap(p.tone->load(), -9.0f, 9.0f));
    float maxGr = 0.0f;

    float* chan[1] = { dry.data() };
    juce::dsp::AudioBlock<float> block(chan, 1, (size_t)count);
    auto up = oversampler.processSamplesUp(block);
    float* u = up.getChannelPointer(0);
    for (size_t k = 0; k < up.getNumSamples(); ++k)
    {
        const float g = driveSmooth.getNextValue();
        float x = u[k];
        switch (dist)
        {
            case 0: x = std::tanh(x * g) / std::tanh(juce::jmax(g, 0.5f)); break;
            case 1: x = juce::jlimit(-1.0f, 1.0f, x * g); break;
            case 2: { const float t = x * g * 0.25f - 0.25f; x = 4.0f * std::abs((t - std::floor(t)) - 0.5f) - 1.0f; break; }
            default: x = std::round(juce::jlimit(-1.0f, 1.0f, x * g) * 8.0f) / 8.0f; break;
        }
        // DC blocker (asymmetry from folding / steps)
        const float y = x - dcX + dcR * dcY; dcX = x; dcY = y; x = y;

        if (compOn)
        {
            const float a = std::abs(x);
            compEnv = a > compEnv ? aC * compEnv + (1.0f - aC) * a : rC * compEnv + (1.0f - rC) * a;
            const float over = 20.0f * std::log10(compEnv + 1.0e-9f) - thrDb;
            float gr = 0.0f;
            if (2.0f * over > knee) gr = over * (1.0f - 1.0f / ratio);
            else if (2.0f * over > -knee) { const float t = over + knee * 0.5f; gr = (1.0f - 1.0f / ratio) * t * t / (2.0f * knee); }
            maxGr = juce::jmax(maxGr, gr);
            x *= dbToGain(-gr) * makeup;
        }
        x = toneF.process(highCutF.process(lowCutF.process(x)));
        x *= outSmooth.getNextValue();
        if (limitOn)
        {
            float a = std::abs(x);
            if (a > kneeLevel) a = kneeLevel + (ceil - kneeLevel) * std::tanh((a - kneeLevel) / (ceil - kneeLevel));
            x = std::copysign(a, x);
        }
        u[k] = x;
    }
    oversampler.processSamplesDown(block);

    // ---- 3) stereo, final safety, visuals
    const float width = p.stereo->load() * 0.7f;
    const int delaySamples = juce::jlimit(1, 200, (int)(0.0004 * fs));
    const float lpA = 1.0f - std::exp(-(float)(twoPi * 150.0 / fs));
    const int decim = juce::jmax(1, (int)(fs * kScopeSpan / kScopeSize));
    float blockPeak = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        float x = dry[(size_t)i];
        if (!std::isfinite(x)) x = 0.0f;
        widthLp += lpA * (x - widthLp);
        const float hp = x - widthLp;
        widthDelay[(size_t)widthPos] = hp;
        const float side = widthDelay[(size_t)((widthPos - delaySamples + 256) & 255)] * width;
        widthPos = (widthPos + 1) & 255;
        float l = x + (right ? side : 0.0f), r = right ? x - side : l;

        // true-peak lookahead limiter: estimate the inter-sample peak, derive the gain needed,
        // take the minimum over the lookahead window, smooth it, and apply it to the delayed signal.
        float tp = 0.0f;
        const float in2[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float* h = tpHist[c];
            for (int j = 0; j < kTaps - 1; ++j) h[j] = h[j + 1];
            h[kTaps - 1] = in2[c];
            tp = juce::jmax(tp, std::abs(h[kHalf - 1]), std::abs(h[kHalf]));
            for (int ph = 0; ph < kPhases; ++ph)
            {
                float acc = 0.0f;
                for (int j = 0; j < kTaps; ++j) acc += h[j] * tpCoef[ph][j];
                tp = juce::jmax(tp, std::abs(acc));
            }
        }
        const float target = ceil * 0.985f; // small margin for estimator error
        const float need = (limitOn && tp > target) ? target / tp : 1.0f;
        aRing[(size_t)(lookPos & 127)] = need;
        float gm = 1.0f;
        for (int j = 0; j <= kLook; ++j) gm = juce::jmin(gm, aRing[(size_t)((lookPos - j) & 127)]);
        gmRing[(size_t)(lookPos & 127)] = gm;
        float gain = 0.0f;
        for (int j = 0; j < kLook; ++j) gain += gmRing[(size_t)((lookPos - j) & 127)];
        gain /= (float)kLook;
        delayL[(size_t)(lookPos & 255)] = l; delayR[(size_t)(lookPos & 255)] = r;
        l = delayL[(size_t)((lookPos - kLookDelay) & 255)] * gain;
        r = delayR[(size_t)((lookPos - kLookDelay) & 255)] * gain;
        ++lookPos;
        if (limitOn) { l = juce::jlimit(-ceil, ceil, l); r = juce::jlimit(-ceil, ceil, r); } // last-resort safety

        left[start + i] = l;
        if (right) right[start + i] = r;

        const float m = 0.5f * (l + r);
        blockPeak = juce::jmax(blockPeak, std::abs(l), std::abs(r));
        const int fw = fftWrite.load(std::memory_order_relaxed);
        fftRing[(size_t)(fw & (kFftSize - 1))] = m;
        fftWrite.store(fw + 1, std::memory_order_release);
        if (std::abs(m) > std::abs(scopeMax)) scopeMax = m;
        if (++scopeCount >= decim)
        {
            const int sw = scopeWrite.load(std::memory_order_relaxed);
            scopeRing[(size_t)(sw % kScopeSize)] = scopeMax;
            scopeWrite.store(sw + 1, std::memory_order_release);
            scopeCount = 0; scopeMax = 0;
        }
    }
    if (blockPeak > peakHold.load()) peakHold.store(blockPeak);
    if (maxGr > grHold.load()) grHold.store(maxGr);
}

void KickLabAudioProcessor::copyScope(float* dest) const
{
    const int w = scopeWrite.load(std::memory_order_acquire);
    for (int i = 0; i < kScopeSize; ++i) dest[i] = scopeRing[(size_t)((w + i) % kScopeSize)];
}
void KickLabAudioProcessor::copyFftInput(float* dest) const
{
    const int w = fftWrite.load(std::memory_order_acquire);
    for (int i = 0; i < kFftSize; ++i) dest[i] = fftRing[(size_t)((w + i) & (kFftSize - 1))];
}

// ---------------------------------------------------------------- Samples
void KickLabAudioProcessor::setSample(std::shared_ptr<const SampleData> s)
{
    {
        const juce::ScopedLock sl(uiSampleLock);
        uiSample = s;
    }
    const juce::SpinLock::ScopedLockType l(pendingLock);
    pendingSample = std::move(s); // old pending is released here, on the message thread
    hasPending.store(true);
}

bool KickLabAudioProcessor::loadSample(const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0) return false;
    const int maxLen = (int)std::min<juce::int64>(reader->lengthInSamples, (juce::int64)(reader->sampleRate * 4.0));
    juce::AudioBuffer<float> tmp((int)reader->numChannels, maxLen);
    reader->read(&tmp, 0, maxLen, 0, true, true);
    auto s = std::make_shared<SampleData>();
    s->sampleRate = reader->sampleRate;
    s->name = file.getFileName();
    s->data.assign((size_t)maxLen, 0.0f);
    for (int c = 0; c < tmp.getNumChannels(); ++c)
        for (int i = 0; i < maxLen; ++i) s->data[(size_t)i] += tmp.getSample(c, i) / (float)tmp.getNumChannels();
    setSample(std::move(s));
    return true;
}
void KickLabAudioProcessor::clearSample() { setSample(std::make_shared<SampleData>()); }

juce::String KickLabAudioProcessor::getLoadedSampleName() const
{
    const juce::ScopedLock sl(uiSampleLock);
    return (uiSample && !uiSample->data.empty()) ? uiSample->name : juce::String();
}

// ---------------------------------------------------------------- State
void KickLabAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::shared_ptr<const SampleData> s;
    { const juce::ScopedLock sl(uiSampleLock); s = uiSample; }
    if (s && !s->data.empty())
    {
        std::vector<juce::int16> pcm(s->data.size());
        for (size_t i = 0; i < pcm.size(); ++i)
            pcm[i] = (juce::int16)juce::roundToInt(juce::jlimit(-1.0f, 1.0f, s->data[i]) * 32767.0f);
        juce::ValueTree node("KICKLAB_SAMPLE");
        node.setProperty("name", s->name, nullptr);
        node.setProperty("rate", s->sampleRate, nullptr);
        node.setProperty("pcm", juce::Base64::toBase64(pcm.data(), pcm.size() * sizeof(juce::int16)), nullptr);
        state.addChild(node, -1, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void KickLabAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(parameters.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    auto node = tree.getChildWithName("KICKLAB_SAMPLE");
    std::shared_ptr<SampleData> s;
    if (node.isValid())
    {
        juce::MemoryOutputStream out;
        if (juce::Base64::convertFromBase64(out, node["pcm"].toString()) && out.getDataSize() >= 4)
        {
            s = std::make_shared<SampleData>();
            s->name = node["name"].toString();
            s->sampleRate = (double)node["rate"];
            if (s->sampleRate < 1000.0) s->sampleRate = 44100.0;
            const auto* pcm = static_cast<const juce::int16*>(out.getData());
            const size_t num = out.getDataSize() / sizeof(juce::int16);
            s->data.resize(num);
            for (size_t i = 0; i < num; ++i) s->data[i] = (float)pcm[i] / 32767.0f;
        }
        tree.removeChild(node, nullptr);
    }
    parameters.replaceState(tree);
    if (s) setSample(s); else clearSample();
}

juce::AudioProcessorEditor* KickLabAudioProcessor::createEditor() { return new KickLabAudioProcessorEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KickLabAudioProcessor(); }

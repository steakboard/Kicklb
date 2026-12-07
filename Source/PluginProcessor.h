#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

// Small RBJ biquad (no allocation, safe to retune on the audio thread).
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
    void setLowPass(double fs, double f, double q = 0.7071) noexcept;
    void setHighPass(double fs, double f, double q = 0.7071) noexcept;
    void setHighShelf(double fs, double f, double gainDb) noexcept;
private:
    void set(double B0, double B1, double B2, double A0, double A1, double A2) noexcept;
};

struct SampleData
{
    std::vector<float> data;     // mono
    double sampleRate = 44100.0;
    juce::String name;
};

class KickLabAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kScopeSize = 512;
    static constexpr int kFftSize   = 2048;

    KickLabAudioProcessor();
    ~KickLabAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "KICK LAB"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // --- UI-facing API (message thread) ---
    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    bool loadSample(const juce::File& file);
    void clearSample();
    juce::String getLoadedSampleName() const;
    void applyPreset(int styleIndex);
    void fireKick() { fireRequest.store(true); }

    // --- Visual feedback (written by audio thread, read by UI) ---
    float takePeak()      { return peakHold.exchange(0.0f); }
    float takeReduction() { return grHold.exchange(0.0f); }
    int   getTriggerCount() const { return triggerCount.load(); }
    void  copyScope(float* dest) const;      // kScopeSize values, oldest -> newest
    void  copyFftInput(float* dest) const;   // kFftSize values, oldest -> newest

    static const char* styleName(int i);

private:
    struct P
    {
        std::atomic<float> *style, *keytrack, *tune, *start, *end, *pitchDecay, *decay, *body, *click, *noise, *sub,
            *texture, *sampleMix, *attack, *sustain, *punch, *glue, *crush, *recovery, *distType, *drive, *bits,
            *tone, *lowCut, *highCut, *stereo, *output, *limit, *ceiling;
    } p {};

    // Sample layer
    juce::AudioFormatManager formatManager;
    std::shared_ptr<const SampleData> activeSample;   // audio thread only
    std::shared_ptr<const SampleData> pendingSample;  // handed over under lock
    std::shared_ptr<const SampleData> uiSample;       // message thread copy (state saving / name)
    juce::SpinLock pendingLock;
    std::atomic<bool> hasPending { false };
    mutable juce::CriticalSection uiSampleLock;
    void setSample(std::shared_ptr<const SampleData> s);

    // Voice
    double fs = 44100.0;
    bool active = false;
    double phase = 0, subPhase = 0, fmPhase = 0, samplePos = 0;
    float env = 0, pitchEnv = 0, clickEnv = 0, atkEnv = 0, slowEnv = 0, velGain = 1, keyRatio = 1, noiseLp = 0;
    int age = 0;
    bool samplePlaying = false;
    int holdCounter = 0; float holdValue = 0;
    juce::Random rng;
    std::atomic<bool> fireRequest { false };
    std::atomic<int> triggerCount { 0 };
    void trigger(float velocity, int note);

    // FX chain (runs at 4x)
    juce::dsp::Oversampling<float> oversampler { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::SmoothedValue<float> driveSmooth, outSmooth;
    Biquad lowCutF, highCutF, toneF;
    float dcX = 0, dcY = 0, compEnv = 0;
    int maxChunk = 512;
    std::vector<float> dry;

    // Stereo widener
    std::vector<float> widthDelay; int widthPos = 0; float widthLp = 0;

    // True-peak lookahead limiter (final stage, 1x): estimates inter-sample peaks with a 8x sinc interpolator.
    static constexpr int kLook = 64, kTaps = 32, kPhases = 7, kHalf = kTaps / 2, kLookDelay = kLook + kHalf - 1;
    std::array<float, 256> delayL {}, delayR {};
    std::array<float, 128> aRing {}, gmRing {};
    float tpHist[2][kTaps] {};
    float tpCoef[kPhases][kTaps] {};
    int lookPos = 0;

    // Visualisation
    std::array<float, kScopeSize> scopeRing {};
    std::array<float, kFftSize> fftRing {};
    std::atomic<int> scopeWrite { 0 }, fftWrite { 0 };
    int scopeCount = 0; float scopeMax = 0;
    std::atomic<float> peakHold { 0.0f }, grHold { 0.0f };

    void processChunk(float* left, float* right, int start, int count,
                      juce::MidiBufferIterator& it, const juce::MidiBufferIterator& end);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KickLabAudioProcessor)
};

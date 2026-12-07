#pragma once
#include "PluginProcessor.h"

class CyberLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CyberLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos,
                          float startAngle, float endAngle, juce::Slider&) override;
};

class KickLabAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    public juce::FileDragAndDropTarget,
                                    private juce::Timer
{
public:
    explicit KickLabAudioProcessorEditor(KickLabAudioProcessor&);
    ~KickLabAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // Used by the headless test to freeze/force animation state.
    void renderSnapshotTick() { timerCallback(); }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };
    struct Part { juce::Image img; float cx, cy, dirX, dirY, phase; };

    KickLabAudioProcessor& proc;
    CyberLookAndFeel laf; // must outlive the components below

    std::vector<std::unique_ptr<Knob>> knobs;
    Knob* addKnob(const char* id, const char* label);

    juce::Label title, sampleLabel;
    juce::ComboBox styleBox, distBox;
    juce::TextButton presetButtons[4], importButton { "IMPORT SAMPLE" }, clearButton { "X" }, fireButton { "FIRE KICK" };
    juce::ToggleButton safeButton { "SAFE CEILING" }, keyButton { "KEY TRACK" };
    std::unique_ptr<ComboAttachment> styleAtt, distAtt;
    std::unique_ptr<ButtonAttachment> safeAtt, keyAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    // layout rectangles
    juce::Rectangle<int> genPanel, dynPanel, destPanel, specPanel, stagePanel, scopePanel, meterPanel;

    // visual state
    std::array<Part, 6> parts;
    juce::dsp::FFT fft { 11 };
    juce::dsp::WindowingFunction<float> window { (size_t)KickLabAudioProcessor::kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 * KickLabAudioProcessor::kFftSize> fftData {};
    std::array<float, 64> bands {};
    std::array<float, KickLabAudioProcessor::kScopeSize> scope {};
    double lastTime = 0, animTime = 0;
    int lastTrigger = 0;
    float bounce = 0, level = 0, peakDisp = 0, grDisp = 0, ringT = 1.0f, driveAmt = 0, bitsAmt = 0;
    juce::Random rng;

    void timerCallback() override;
    void loadFile(const juce::File&);
    void updateSampleLabel();
    void drawPanel(juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void drawStage(juce::Graphics&, juce::Rectangle<float>);
    void drawScope(juce::Graphics&, juce::Rectangle<float>);
    void drawSpectrum(juce::Graphics&, juce::Rectangle<float>);
    void drawMeters(juce::Graphics&, juce::Rectangle<float>);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KickLabAudioProcessorEditor)
};

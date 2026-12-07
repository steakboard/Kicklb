#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour kBg(0xff080a12), kPanel(0xff0f1424), kPanel2(0xff161c30), kLine(0xff262e48),
                   kCyan(0xff2de2ff), kViolet(0xff9b5cff), kPink(0xffff4fa3), kText(0xffd7def0), kMuted(0xff7c88a6);

juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}
}

// ------------------------------------------------------------ LookAndFeel
CyberLookAndFeel::CyberLookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, kText);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, kMuted);
    setColour(juce::ComboBox::backgroundColourId, kPanel2);
    setColour(juce::ComboBox::textColourId, kText);
    setColour(juce::ComboBox::outlineColourId, kLine);
    setColour(juce::ComboBox::arrowColourId, kCyan);
    setColour(juce::PopupMenu::backgroundColourId, kPanel2);
    setColour(juce::PopupMenu::textColourId, kText);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, kViolet);
    setColour(juce::TextButton::buttonColourId, kPanel2);
    setColour(juce::TextButton::buttonOnColourId, kViolet);
    setColour(juce::TextButton::textColourOffId, kText);
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    setColour(juce::ToggleButton::textColourId, kText);
    setColour(juce::ToggleButton::tickColourId, kCyan);
    setColour(juce::ToggleButton::tickDisabledColourId, kMuted);
    setColour(juce::TextEditor::backgroundColourId, kPanel2);
    setColour(juce::TextEditor::textColourId, kText);
}

void CyberLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(3.0f);
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float arcR = r - 3.0f;
    const float ang = a0 + pos * (a1 - a0);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? a0 + (a1 - a0) * (float)s.valueToProportionOfLength(0.0) : a0;

    juce::Path track;
    track.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour(juce::Colour(0xff222a40));
    g.strokePath(track, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, juce::jmin(from, ang), juce::jmax(from, ang), true);
    g.setColour(kCyan.withAlpha(0.16f));
    g.strokePath(val, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill(juce::ColourGradient(kCyan, c.x - r, c.y, kViolet, c.x + r, c.y, false));
    g.strokePath(val, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float br = r - 9.0f;
    g.setColour(juce::Colour(0xff121830)); g.fillEllipse(c.x - br, c.y - br, br * 2, br * 2);
    g.setColour(juce::Colour(0xff35406a)); g.drawEllipse(c.x - br, c.y - br, br * 2, br * 2, 1.2f);
    const float s0 = std::sin(ang), c0 = std::cos(ang);
    g.setColour(juce::Colours::white);
    g.drawLine(c.x + s0 * br * 0.3f, c.y - c0 * br * 0.3f, c.x + s0 * br * 0.9f, c.y - c0 * br * 0.9f, 2.2f);
}

// ------------------------------------------------------------ Editor
KickLabAudioProcessorEditor::Knob* KickLabAudioProcessorEditor::addKnob(const char* id, const char* text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
    k->slider.setDoubleClickReturnValue(true, 0.0); // overridden by the attachment's default
    k->slider.setPopupDisplayEnabled(false, false, nullptr);
    k->label.setText(text, juce::dontSendNotification);
    k->label.setFont(font(10.5f, true));
    k->label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(k->slider);
    addAndMakeVisible(k->label);
    k->attachment = std::make_unique<SliderAttachment>(proc.parameters, id, k->slider);
    knobs.push_back(std::move(k));
    return knobs.back().get();
}

KickLabAudioProcessorEditor::KickLabAudioProcessorEditor(KickLabAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    setLookAndFeel(&laf);

    // robot parts, in "robot space" (half resolution of the original drawing)
    struct Def { const char* data; int size; float cx, cy, dx, dy, ph; };
    const Def defs[6] = {
        { BinaryData::robot_head_png,  BinaryData::robot_head_pngSize,  263.8f, 154.3f,  0.0f, -1.0f, 0.0f },
        { BinaryData::robot_torso_png, BinaryData::robot_torso_pngSize, 361.3f, 319.8f,  0.3f,  0.2f, 0.7f },
        { BinaryData::robot_handl_png, BinaryData::robot_handl_pngSize, 189.8f, 367.5f, -1.0f,  0.0f, 1.4f },
        { BinaryData::robot_handr_png, BinaryData::robot_handr_pngSize, 508.3f, 395.0f,  1.0f,  0.1f, 2.1f },
        { BinaryData::robot_footl_png, BinaryData::robot_footl_pngSize, 246.5f, 528.3f, -0.6f,  1.0f, 2.8f },
        { BinaryData::robot_footr_png, BinaryData::robot_footr_pngSize, 439.0f, 520.3f,  0.6f,  1.0f, 3.5f } };
    for (int i = 0; i < 6; ++i)
        parts[(size_t)i] = { juce::ImageCache::getFromMemory(defs[i].data, defs[i].size), defs[i].cx, defs[i].cy, defs[i].dx, defs[i].dy, defs[i].ph };

    title.setText("KICK LAB", juce::dontSendNotification);
    title.setFont(font(32.0f, true));
    title.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(title);

    sampleLabel.setFont(font(11.0f));
    sampleLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(sampleLabel);
    updateSampleLabel();

    const char* presetNames[4] = { "808", "TECHNO", "TEKNO", "HARD" };
    for (int i = 0; i < 4; ++i)
    {
        presetButtons[i].setButtonText(presetNames[i]);
        presetButtons[i].setClickingTogglesState(false);
        presetButtons[i].onClick = [this, i] { proc.applyPreset(i); };
        addAndMakeVisible(presetButtons[i]);
    }

    styleBox.addItemList({ "808 / SUB", "TECHNO", "TEKNO / TRIBE", "HARD / INDUSTRIAL" }, 1);
    distBox.addItemList({ "SOFT CLIP", "HARD CLIP", "WAVEFOLD", "DIGITAL STEPS" }, 1);
    addAndMakeVisible(styleBox); addAndMakeVisible(distBox);
    styleAtt = std::make_unique<ComboAttachment>(proc.parameters, "style", styleBox);
    distAtt  = std::make_unique<ComboAttachment>(proc.parameters, "distType", distBox);

    addAndMakeVisible(safeButton); addAndMakeVisible(keyButton);
    safeAtt = std::make_unique<ButtonAttachment>(proc.parameters, "limit", safeButton);
    keyAtt  = std::make_unique<ButtonAttachment>(proc.parameters, "keytrack", keyButton);

    importButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser>("Load a kick or texture sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadFile(fc.getResult()); });
    };
    clearButton.onClick = [this] { proc.clearSample(); updateSampleLabel(); };
    fireButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a1038));
    fireButton.setColour(juce::TextButton::textColourOffId, kPink);
    fireButton.onClick = [this] { proc.fireKick(); };
    addAndMakeVisible(importButton); addAndMakeVisible(clearButton); addAndMakeVisible(fireButton);

    // knobs, in layout order
    addKnob("tune", "TUNE");      addKnob("start", "START PITCH"); addKnob("end", "END PITCH");
    addKnob("pitchDecay", "PITCH DROP"); addKnob("decay", "DECAY");
    addKnob("body", "BODY"); addKnob("click", "CLICK"); addKnob("noise", "NOISE"); addKnob("sub", "SUB");
    addKnob("texture", "TEXTURE"); addKnob("sampleMix", "SYNTH > SAMPLE");
    addKnob("attack", "ATTACK"); addKnob("sustain", "SUSTAIN"); addKnob("punch", "PUNCH");
    addKnob("glue", "GLUE"); addKnob("crush", "CRUSH"); addKnob("recovery", "RECOVERY");
    addKnob("drive", "DRIVE"); addKnob("bits", "BITCRUSH"); addKnob("tone", "TONE"); addKnob("lowCut", "LOW CUT");
    addKnob("highCut", "HIGH CUT"); addKnob("stereo", "STEREO"); addKnob("output", "OUTPUT"); addKnob("ceiling", "CEILING");

    setWantsKeyboardFocus(false);
    setSize(1120, 740); // last: resized() needs every child component to exist
    lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz(60);
}

KickLabAudioProcessorEditor::~KickLabAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void KickLabAudioProcessorEditor::loadFile(const juce::File& f)
{
    if (!proc.loadSample(f))
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "KICK LAB", "Could not read this audio file.");
    updateSampleLabel();
}
void KickLabAudioProcessorEditor::updateSampleLabel()
{
    const auto name = proc.getLoadedSampleName();
    sampleLabel.setText(name.isEmpty() ? "NO SAMPLE  -  drop a WAV / AIFF / FLAC / OGG here" : "SAMPLE: " + name, juce::dontSendNotification);
    sampleLabel.setColour(juce::Label::textColourId, name.isEmpty() ? kMuted : kCyan);
}
bool KickLabAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    return files.size() > 0 && juce::File(files[0]).hasFileExtension("wav;aif;aiff;flac;ogg");
}
void KickLabAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    if (files.size() > 0) loadFile(juce::File(files[0]));
}

void KickLabAudioProcessorEditor::resized()
{
    title.setBounds(22, 10, 210, 44);
    for (int i = 0; i < 4; ++i) presetButtons[i].setBounds(250 + i * 126, 18, 118, 32);
    importButton.setBounds(776, 18, 120, 32);
    clearButton.setBounds(900, 18, 30, 32);
    sampleLabel.setBounds(936, 18, 170, 32);

    genPanel   = { 16, 66, 744, 246 };
    dynPanel   = { 16, 320, 744, 128 };
    destPanel  = { 16, 456, 744, 148 };
    specPanel  = { 16, 612, 744, 112 };
    stagePanel = { 776, 66, 328, 372 };
    scopePanel = { 776, 446, 328, 110 };
    meterPanel = { 776, 564, 328, 160 };

    styleBox.setBounds(genPanel.getRight() - 196, genPanel.getY() + 6, 184, 24);
    keyButton.setBounds(genPanel.getRight() - 316, genPanel.getY() + 6, 110, 24);
    distBox.setBounds(destPanel.getRight() - 196, destPanel.getY() + 6, 184, 24);
    safeButton.setBounds(destPanel.getRight() - 346, destPanel.getY() + 6, 140, 24);
    fireButton.setBounds(meterPanel.getX() + 16, meterPanel.getBottom() - 56, meterPanel.getWidth() - 32, 44);

    auto place = [this](int first, int count, juce::Rectangle<int> area)
    {
        const int cell = area.getWidth() / count;
        for (int i = 0; i < count; ++i)
        {
            auto r = juce::Rectangle<int>(area.getX() + i * cell, area.getY(), cell, area.getHeight());
            knobs[(size_t)(first + i)]->label.setBounds(r.removeFromTop(14));
            knobs[(size_t)(first + i)]->slider.setBounds(r);
        }
    };
    // generator: 5 knobs centred on row A, 6 on row B
    place(0, 5, { genPanel.getX() + 62 + 6, genPanel.getY() + 36, 124 * 5 - 12, 104 });
    place(5, 6, { genPanel.getX() + 6, genPanel.getY() + 36 + 104, 744 - 12, 104 });
    place(11, 6, { dynPanel.getX() + 6, dynPanel.getY() + 30, 744 - 12, 96 });
    place(17, 8, { destPanel.getX() + 6, destPanel.getY() + 34, 744 - 12, 110 });
}

// ------------------------------------------------------------ Animation
void KickLabAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = (float)juce::jlimit(0.001, 0.1, now - lastTime);
    lastTime = now; animTime += dt;

    const int tc = proc.getTriggerCount();
    if (tc != lastTrigger) { lastTrigger = tc; bounce = 1.0f; ringT = 0.0f; }
    bounce *= std::exp(-dt * 7.0f);
    ringT = juce::jmin(1.0f, ringT + dt * 1.8f);

    const float pk = proc.takePeak(), gr = proc.takeReduction();
    peakDisp = juce::jmax(pk, peakDisp * std::exp(-dt * 3.0f));
    level = juce::jmax(pk, level * std::exp(-dt * 7.0f));
    grDisp = juce::jmax(gr, grDisp * std::exp(-dt * 4.0f));
    driveAmt = proc.parameters.getRawParameterValue("drive")->load() / 36.0f;
    bitsAmt = proc.parameters.getRawParameterValue("bits")->load();

    const int style = (int)proc.parameters.getRawParameterValue("style")->load();
    for (int i = 0; i < 4; ++i) presetButtons[i].setToggleState(i == style, juce::dontSendNotification);

    proc.copyScope(scope.data());
    proc.copyFftInput(fftData.data());
    window.multiplyWithWindowingTable(fftData.data(), (size_t)KickLabAudioProcessor::kFftSize);
    fft.performFrequencyOnlyForwardTransform(fftData.data());
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const double binHz = sr / KickLabAudioProcessor::kFftSize;
    for (int i = 0; i < 64; ++i)
    {
        const double lo = 30.0 * std::pow(600.0, i / 64.0), hi = 30.0 * std::pow(600.0, (i + 1) / 64.0);
        const int b0 = juce::jmax(1, (int)(lo / binHz)), b1 = juce::jmax(b0 + 1, (int)std::ceil(hi / binHz));
        float m = 0.0f;
        for (int b = b0; b <= juce::jmin(b1, KickLabAudioProcessor::kFftSize / 2 - 1); ++b) m = juce::jmax(m, fftData[(size_t)b]);
        const float tilt = 2.5f * std::log2((float)(lo / 100.0));
        const float db = juce::Decibels::gainToDecibels(m / 512.0f, -100.0f) + tilt;
        const float v = juce::jlimit(0.0f, 1.0f, (db + 80.0f) / 80.0f);
        bands[(size_t)i] = juce::jmax(v, bands[(size_t)i] * std::exp(-dt * 6.0f));
    }
    repaint();
}

// ------------------------------------------------------------ Painting
void KickLabAudioProcessorEditor::drawPanel(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    g.setColour(kPanel); g.fillRoundedRectangle(r.toFloat(), 10.0f);
    g.setColour(kLine);  g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 10.0f, 1.0f);
    g.setColour(kViolet); g.fillRect(r.getX() + 12, r.getY() + 11, 3, 13);
    g.setColour(kCyan);   g.setFont(font(11.5f, true));
    g.drawText(text, r.getX() + 21, r.getY() + 6, 300, 22, juce::Justification::centredLeft);
}

void KickLabAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBg);
    g.setColour(juce::Colour(0xff0d1220));
    for (int x = 0; x < getWidth(); x += 28) g.drawVerticalLine(x, 0.0f, (float)getHeight());
    for (int y = 0; y < getHeight(); y += 28) g.drawHorizontalLine(y, 0.0f, (float)getWidth());
    g.setGradientFill(juce::ColourGradient(kCyan, 0, 0, kViolet, (float)getWidth(), 0, false));
    g.fillRect(0, 0, getWidth(), 3);

    g.setColour(kPink); g.setFont(font(10.0f, true));
    g.drawText("KICK DESIGNER  //  V1.0", 24, 50, 200, 14, juce::Justification::left);

    drawPanel(g, genPanel, "GENERATOR");
    drawPanel(g, dynPanel, "TRANSIENT  /  DYNAMICS  (compression made simple)");
    drawPanel(g, destPanel, "DESTRUCTION  /  TONE  /  OUTPUT");
    drawPanel(g, specPanel, "SPECTRUM");
    drawPanel(g, stagePanel, "MASCOT  //  LIVE REACTOR");
    drawPanel(g, scopePanel, "OSCILLOSCOPE");
    drawPanel(g, meterPanel, "LEVELS");

    drawStage(g, stagePanel.toFloat().reduced(6.0f).withTrimmedTop(24.0f));
    drawScope(g, scopePanel.toFloat().reduced(10.0f).withTrimmedTop(24.0f));
    drawSpectrum(g, specPanel.toFloat().reduced(12.0f).withTrimmedTop(22.0f));
    drawMeters(g, meterPanel.toFloat().reduced(14.0f).withTrimmedTop(24.0f).withTrimmedBottom(64.0f));
}

void KickLabAudioProcessorEditor::drawStage(juce::Graphics& g, juce::Rectangle<float> s)
{
    juce::Graphics::ScopedSaveState outer(g);
    g.reduceClipRegion(s.toNearestInt());
    const auto c = s.getCentre();
    const float glow = juce::jlimit(0.0f, 1.0f, level * 1.4f);

    g.setGradientFill(juce::ColourGradient(kViolet.withAlpha(0.10f + glow * 0.30f), c.x, c.y, juce::Colours::transparentBlack, c.x + 170, c.y, true));
    g.fillEllipse(c.x - 190, c.y - 190, 380, 380);
    if (ringT < 1.0f)
    {
        const float rad = juce::jmap(ringT, 60.0f, 190.0f);
        g.setColour(kCyan.withAlpha((1.0f - ringT) * 0.55f));
        g.drawEllipse(c.x - rad, c.y - rad, rad * 2, rad * 2, 2.5f);
        const float r2 = juce::jmap(juce::jmax(0.0f, ringT - 0.15f), 60.0f, 190.0f);
        g.setColour(kPink.withAlpha((1.0f - ringT) * 0.35f));
        g.drawEllipse(c.x - r2, c.y - r2, r2 * 2, r2 * 2, 1.5f);
    }

    const float sc = juce::jmin(s.getWidth() / 480.0f, (s.getHeight() - 26.0f) / 590.0f);
    const float melt = juce::jlimit(0.0f, 1.0f, (driveAmt - 0.45f) / 0.5f + bitsAmt * 0.4f);
    const float shake = driveAmt * 2.2f * sc + glow * 1.2f;
    const float comp = juce::jlimit(0.0f, 1.0f, grDisp / 18.0f);
    const float gx = 1.0f + comp * 0.10f + bounce * 0.03f, gy = 1.0f - comp * 0.16f - bounce * 0.04f;
    const float baseY = c.y + (585.0f - 314.0f) * sc - 8.0f;

    // floor shadow
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(c.x - 120 * sc * gx, baseY - 4.0f, 240 * sc * gx, 16.0f * sc + 4.0f);

    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    for (size_t i = 0; i < parts.size(); ++i)
    {
        auto& pt = parts[i];
        if (!pt.img.isValid()) continue;
        const float t = (float)animTime;
        float ox = 0, oy = 0, rot = 0, sp = 1.0f;
        oy += std::sin(t * 2.0f + pt.phase) * 3.0f;                      // idle float
        if (i == 0) { oy -= bounce * 9.0f; rot += std::sin(t * 1.3f) * 0.03f + bounce * 0.05f; }
        if (i == 2 || i == 3) { ox += pt.dirX * bounce * 16.0f; oy -= bounce * 10.0f; rot += pt.dirX * (0.12f * bounce + std::sin(t * 2.6f + pt.phase) * 0.05f); }
        if (i >= 4) { oy += bounce * 3.0f; }
        sp += bounce * 0.06f * (i == 0 ? 1.0f : 0.5f);
        ox += pt.dirX * melt * 34.0f; oy += pt.dirY * melt * 28.0f; rot += pt.dirX * melt * 0.25f;
        ox += (rng.nextFloat() - 0.5f) * 2.0f * shake / sc; oy += (rng.nextFloat() - 0.5f) * 2.0f * shake / sc;
        rot += (rng.nextFloat() - 0.5f) * driveAmt * 0.06f;

        float px = c.x + (pt.cx + ox - 347.0f) * sc, py = c.y + (pt.cy + oy - 314.0f) * sc;
        px = c.x + (px - c.x) * gx; py = baseY + (py - baseY) * gy;
        const float w = (float)pt.img.getWidth(), h = (float)pt.img.getHeight();
        const auto tf = juce::AffineTransform::translation(-w * 0.5f, -h * 0.5f)
                            .scaled(sc * sp * gx, sc * sp * gy).rotated(rot).translated(px, py);
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(tf);
        g.drawImageAt(pt.img, 0, 0);
        if (i == 0) // glowing eyes on the head
        {
            const auto eye = juce::Colour::fromRGB(45, 226, 255).interpolatedWith(kPink, melt);
            const float a = 0.55f + glow * 0.45f;
            const float cx = w * 0.5f, cy = h * 0.5f;
            g.setColour(eye.withAlpha(a * 0.35f)); g.fillEllipse(cx + 51.5f - 9, cy + 14.5f - 16, 18, 32); g.fillEllipse(cx + 2.5f - 14, cy + 53 - 9, 28, 18);
            g.setColour(eye.withAlpha(a));          g.fillEllipse(cx + 51.5f - 4.5f, cy + 14.5f - 10, 9, 20); g.fillEllipse(cx + 2.5f - 8, cy + 53 - 4.5f, 16, 9);
        }
    }

    const char* mood = melt > 0.6f ? "MELTDOWN" : driveAmt > 0.5f ? "OVERLOAD" : comp > 0.45f ? "SQUASHED" : level > 0.15f ? "PUMPING" : "IDLE";
    g.setColour(melt > 0.6f ? kPink : kCyan); g.setFont(font(11.0f, true));
    g.drawText(juce::String("STATE: ") + mood + "   |   " + KickLabAudioProcessor::styleName((int)proc.parameters.getRawParameterValue("style")->load()),
               s.withTrimmedTop(s.getHeight() - 20.0f).toNearestInt(), juce::Justification::centred);
}

void KickLabAudioProcessorEditor::drawScope(juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour(juce::Colour(0xff0a0e1a)); g.fillRoundedRectangle(r, 6.0f);
    g.setColour(kLine);
    g.drawHorizontalLine((int)r.getCentreY(), r.getX(), r.getRight());
    g.setColour(kLine.withAlpha(0.5f));
    g.drawHorizontalLine((int)(r.getY() + 4), r.getX(), r.getRight());
    g.drawHorizontalLine((int)(r.getBottom() - 4), r.getX(), r.getRight());

    juce::Path p, fill;
    const float half = r.getHeight() * 0.5f - 4.0f, cy = r.getCentreY();
    for (int i = 0; i < KickLabAudioProcessor::kScopeSize; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float)i / (float)(KickLabAudioProcessor::kScopeSize - 1);
        const float y = cy - juce::jlimit(-1.0f, 1.0f, scope[(size_t)i]) * half;
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    g.setColour(kViolet.withAlpha(0.28f)); g.strokePath(p, juce::PathStrokeType(6.0f));
    g.setColour(kCyan);                    g.strokePath(p, juce::PathStrokeType(1.6f));
}

void KickLabAudioProcessorEditor::drawSpectrum(juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour(juce::Colour(0xff0a0e1a)); g.fillRoundedRectangle(r, 6.0f);
    const float bw = r.getWidth() / 64.0f;
    for (int i = 0; i < 64; ++i)
    {
        const float h = bands[(size_t)i] * (r.getHeight() - 6.0f);
        const float x = r.getX() + i * bw;
        g.setGradientFill(juce::ColourGradient(kPink, x, r.getBottom() - h, kCyan, x, r.getBottom(), false));
        g.fillRect(x + 1.0f, r.getBottom() - 3.0f - h, bw - 2.0f, h);
    }
    g.setColour(kMuted); g.setFont(font(9.5f));
    const char* marks[] = { "50", "100", "500", "1k", "5k", "10k" };
    const double fm[] = { 50, 100, 500, 1000, 5000, 10000 };
    for (int i = 0; i < 6; ++i)
    {
        const float x = r.getX() + (float)(std::log(fm[i] / 30.0) / std::log(600.0)) * r.getWidth();
        g.drawText(marks[i], (int)x - 16, (int)r.getY() + 1, 32, 12, juce::Justification::centred);
    }
}

void KickLabAudioProcessorEditor::drawMeters(juce::Graphics& g, juce::Rectangle<float> r)
{
    auto bar = [&](juce::Rectangle<float> b, float v, juce::Colour c1, juce::Colour c2, const juce::String& name, const juce::String& val)
    {
        g.setColour(kMuted); g.setFont(font(10.0f, true));
        g.drawText(name, b.withHeight(14.0f).toNearestInt(), juce::Justification::left);
        g.drawText(val, b.withHeight(14.0f).toNearestInt(), juce::Justification::right);
        auto t = b.withTrimmedTop(15.0f).withHeight(11.0f);
        g.setColour(juce::Colour(0xff0a0e1a)); g.fillRoundedRectangle(t, 5.0f);
        g.setGradientFill(juce::ColourGradient(c1, t.getX(), 0, c2, t.getRight(), 0, false));
        g.fillRoundedRectangle(t.withWidth(juce::jmax(0.0f, t.getWidth() * juce::jlimit(0.0f, 1.0f, v))), 5.0f);
    };
    const float db = juce::Decibels::gainToDecibels(peakDisp, -60.0f);
    bar(r.withHeight(28.0f), (db + 60.0f) / 60.0f, kCyan, db > -1.0f ? kPink : kViolet, "OUTPUT PEAK", juce::String(db, 1) + " dBFS");
    bar(r.withTrimmedTop(34.0f).withHeight(28.0f), grDisp / 24.0f, kViolet, kPink, "COMPRESSION", juce::String(grDisp, 1) + " dB");
}

// Headless sanity test for KICK LAB: renders every preset offline, checks the safety ceiling,
// NaNs, sample import, state save/restore, and writes WAV + UI snapshot files for inspection.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; std::printf("  FAIL: %s\n", msg); } else std::printf("  ok:   %s\n", msg); } while (0)

struct Render { juce::AudioBuffer<float> audio; float peak = 0; bool finite = true; double rms = 0; };

static Render render(KickLabAudioProcessor& p, double sr, int seconds, int block, bool fire = false)
{
    Render r; const int total = (int)(sr * seconds);
    r.audio.setSize(2, total);
    juce::AudioBuffer<float> b(2, block); juce::MidiBuffer m;
    double e = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin(block, total - pos);
        b.setSize(2, n, false, false, true); m.clear();
        if (pos == 0) { if (fire) p.fireKick(); else m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)120), juce::jmin(100, n - 1)); }
        p.processBlock(b, m);
        for (int c = 0; c < 2; ++c)
        {
            r.audio.copyFrom(c, pos, b, c, 0, n);
            for (int i = 0; i < n; ++i) { const float v = b.getSample(c, i); if (!std::isfinite(v)) r.finite = false; r.peak = juce::jmax(r.peak, std::abs(v)); e += v * v; }
        }
    }
    r.rms = std::sqrt(e / (2.0 * total));
    return r;
}
static float truePeak(const juce::AudioBuffer<float>& a)
{
    juce::dsp::Oversampling<float> os(2, 3, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    os.initProcessing((size_t)a.getNumSamples()); juce::AudioBuffer<float> copy(a);
    juce::dsp::AudioBlock<float> blk(copy);
    auto up = os.processSamplesUp(blk); float pk = 0;
    for (size_t c = 0; c < up.getNumChannels(); ++c) for (size_t i = 0; i < up.getNumSamples(); ++i) pk = juce::jmax(pk, std::abs(up.getSample((int)c, (int)i)));
    return pk;
}
static void writeWav(const juce::AudioBuffer<float>& a, double sr, const juce::File& f)
{
    f.deleteFile(); juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os(f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), sr, 2, 24, {}, 0));
    if (w) { os.release(); w->writeFromAudioSampleBuffer(a, 0, a.getNumSamples()); }
}
static void setP(KickLabAudioProcessor& p, const char* id, float v)
{ auto* q = p.parameters.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;
    juce::File out("/tmp/kicklab_out"); out.createDirectory();
    const float ceilingLin = juce::Decibels::decibelsToGain(-0.3f);

    for (int i = 0; i < 4; ++i)
    {
        std::printf("Preset %d (%s)\n", i, KickLabAudioProcessor::styleName(i));
        KickLabAudioProcessor p; p.prepareToPlay(sr, 512); p.applyPreset(i);
        auto r = render(p, sr, 2, 512);
        std::printf("  peak %.2f dBFS  truePeak %.2f dBFS  rms %.1f dBFS  latency %d smp\n",
            juce::Decibels::gainToDecibels(r.peak), juce::Decibels::gainToDecibels(truePeak(r.audio)),
            juce::Decibels::gainToDecibels((float)r.rms), p.getLatencySamples());
        CHECK(r.finite, "no NaN/Inf");
        CHECK(r.rms > 0.005, "audible output");
        CHECK(r.peak <= ceilingLin + 1e-4f, "sample peak <= safe ceiling (-0.3 dB)");
        CHECK(truePeak(r.audio) <= ceilingLin * 1.02f, "TRUE peak <= ceiling (+0.17 dB tolerance)");
        writeWav(r.audio, sr, out.getChildFile("preset" + juce::String(i) + ".wav"));
    }

    std::printf("Extreme settings (drive 36 dB, output +12 dB, stereo 100%%, crush max)\n");
    { KickLabAudioProcessor p; p.prepareToPlay(sr, 512); p.applyPreset(3);
      setP(p, "drive", 36); setP(p, "output", 12); setP(p, "stereo", 1); setP(p, "crush", 1); setP(p, "glue", 1);
      auto r = render(p, sr, 2, 512);
      std::printf("  peak %.2f dBFS  truePeak %.2f dBFS\n", juce::Decibels::gainToDecibels(r.peak), juce::Decibels::gainToDecibels(truePeak(r.audio)));
      CHECK(r.finite, "no NaN/Inf"); CHECK(r.peak <= ceilingLin + 1e-4f, "sample peak <= ceiling"); CHECK(truePeak(r.audio) <= ceilingLin * 1.02f, "TRUE peak <= ceiling");
      writeWav(r.audio, sr, out.getChildFile("extreme.wav")); }

    std::printf("Ceiling OFF must not clamp\n");
    { KickLabAudioProcessor p; p.prepareToPlay(sr, 512); p.applyPreset(3); setP(p, "limit", 0); setP(p, "output", 12);
      auto r = render(p, sr, 1, 512); CHECK(r.peak > 1.0f, "output exceeds 0 dBFS when SAFE CEILING is off"); }

    std::printf("Odd host buffer sizes (64, 1024, 4096 > prepared 512)\n");
    for (int bs : { 64, 1024, 4096 }) { KickLabAudioProcessor p; p.prepareToPlay(sr, 512); auto r = render(p, sr, 1, bs);
      CHECK(r.finite && r.rms > 0.005 && r.peak <= ceilingLin + 1e-4f, ("block " + juce::String(bs)).toRawUTF8()); }

    std::printf("FIRE KICK button path\n");
    { KickLabAudioProcessor p; p.prepareToPlay(sr, 512); auto r = render(p, sr, 1, 512, true); CHECK(r.rms > 0.005, "fireKick() produces sound"); }

    std::printf("Sample import + state round trip\n");
    { juce::AudioBuffer<float> s(1, 4800); for (int i = 0; i < 4800; ++i) s.setSample(0, i, 0.8f * std::sin(i * 0.05f) * std::exp(-i / 1500.0f));
      auto f = out.getChildFile("testsample.wav"); { juce::AudioBuffer<float> st(2, 4800); st.copyFrom(0, 0, s, 0, 0, 4800); st.copyFrom(1, 0, s, 0, 0, 4800); writeWav(st, 48000, f); }
      KickLabAudioProcessor p; p.prepareToPlay(sr, 512);
      CHECK(p.loadSample(f), "WAV loads"); CHECK(p.getLoadedSampleName() == "testsample.wav", "name reported");
      setP(p, "sampleMix", 1); setP(p, "click", 0); setP(p, "drive", 0); setP(p, "glue", 0);
      auto r = render(p, sr, 1, 512); CHECK(r.rms > 0.003, "sample layer audible at mix=100%");
      juce::MemoryBlock mb; p.getStateInformation(mb); std::printf("  state size: %d bytes\n", (int)mb.getSize());
      KickLabAudioProcessor q; q.prepareToPlay(sr, 512); q.setStateInformation(mb.getData(), (int)mb.getSize());
      CHECK(q.getLoadedSampleName() == "testsample.wav", "sample restored from state");
      CHECK(std::abs(q.parameters.getRawParameterValue("sampleMix")->load() - 1.0f) < 1e-4f, "parameters restored");
      auto r2 = render(q, sr, 1, 512); CHECK(r2.rms > 0.003, "restored sample plays"); }

    std::printf("CPU benchmark\n");
    { KickLabAudioProcessor p; p.prepareToPlay(sr, 512); p.applyPreset(3); setP(p, "stereo", 0.5f);
      auto t0 = juce::Time::getMillisecondCounterHiRes(); auto r = render(p, sr, 20, 512);
      auto ms = juce::Time::getMillisecondCounterHiRes() - t0; (void)r;
      std::printf("  20 s of audio in %.0f ms  ->  %.2f %% of one core\n", ms, ms / 200.0); }

    std::printf("UI snapshots\n");
    for (int i : { 1, 3 })
    {
        KickLabAudioProcessor p; p.prepareToPlay(sr, 512); p.applyPreset(i);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        auto* ke = dynamic_cast<KickLabAudioProcessorEditor*>(ed.get());
        juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m;
        for (int blk = 0; blk < 40; ++blk) { m.clear(); if (blk == 0) m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)120), 0);
            p.processBlock(b, m); if (blk == 30) ke->renderSnapshotTick(); }
        ke->renderSnapshotTick();
        auto img = ed->createComponentSnapshot(ed->getLocalBounds());
        juce::PNGImageFormat png; auto f = out.getChildFile("ui_preset" + juce::String(i) + ".png"); f.deleteFile();
        juce::FileOutputStream fo(f); png.writeImageToStream(img, fo);
        std::printf("  wrote %s (%dx%d)\n", f.getFileName().toRawUTF8(), img.getWidth(), img.getHeight());
    }
    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

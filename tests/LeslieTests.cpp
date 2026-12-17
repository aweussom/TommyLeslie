// SPDX-License-Identifier: AGPL-3.0-or-later
#include <PluginProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>
#include <catch2/catch_test_macros.hpp>

namespace
{
void set (PluginProcessor& p, const char* id, float v)
{
    auto* q = p.state.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}
struct Out
{
    std::vector<float> l, r;
    double load = 0;
};
// a chord with eight partials a note, as LazyWheel's own checks use, peak about -12 dB
float chord (double t)
{
    double x = 0;
    for (const double f : { 220.0, 261.63, 329.63, 440.0 })
        for (int h = 1; h <= 8; ++h)
            x += std::sin (2 * 3.14159265358979 * f * h * t) / h;
    return float (0.045 * x);
}
template <class Source>
Out run (PluginProcessor& p, double rate, double seconds, Source source, int block = 256, double wheelAt = -1, int wheel = 127)
{
    Out o;
    juce::AudioBuffer<float> b (2, block);
    const int n = int (seconds * rate) / block * block;
    const auto t0 = juce::Time::getHighResolutionTicks();
    for (int at = 0; at < n; at += block)
    {
        juce::MidiBuffer midi;
        if (const int w = int (wheelAt * rate); wheelAt >= 0 && w >= at && w < at + block)
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, wheel), w - at);
        for (int i = 0; i < block; ++i)
            b.setSample (0, i, source ((at + i) / rate)), b.setSample (1, i, b.getSample (0, i));
        p.processBlock (b, midi);
        o.l.insert (o.l.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        o.r.insert (o.r.end(), b.getReadPointer (1), b.getReadPointer (1) + block);
    }
    o.load = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / (n / rate);
    return o;
}
double db (const std::vector<float>& x, double from, double to, double rate = 48000)
{
    double s = 0;
    for (auto i = size_t (from * rate); i < size_t (to * rate); ++i)
        s += double (x[i]) * x[i];
    return 10 * std::log10 (s / ((to - from) * rate) + 1e-20);
}
double jump (const std::vector<float>& x, size_t from, size_t to)
{
    double m = 0;
    for (size_t i = std::max<size_t> (2, from); i < to; ++i)
        m = std::max (m, std::abs (double (x[i]) - 2 * x[i - 1] + x[i - 2]));
    return m;
}
} // namespace

TEST_CASE ("A chord leaves as loud as it came, at every sample rate, and stays finite")
{
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (const auto& [speed, model] : std::vector<std::pair<float, float>> { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 2.0f }, { 1.0f, 2.0f } })
        {
            PluginProcessor p;
            set (p, ids::model, model);
            set (p, ids::speed, speed);
            p.prepareToPlay (rate, 256);
            const auto o = run (p, rate, 4, chord);
            std::vector<float> in;
            for (int i = 0; i < int (rate); ++i)
                in.push_back (chord (i / rate));
            const double gain = db (o.l, 1, 3.9, rate) - db (in, 0, 1, rate);
            WARN (rate << " Hz, model " << model << ", speed " << speed << ": " << gain << " dB, load " << 100 * o.load << " %");
            CHECK (std::abs (gain) < 4);
            CHECK (std::all_of (o.l.begin(), o.l.end(), [] (float x) { return std::isfinite (x); }));
        }
}

TEST_CASE ("Mix 0 is the input, silence stays silent")
{
    PluginProcessor p;
    set (p, ids::mix, 0);
    p.prepareToPlay (48000, 256);
    const auto o = run (p, 48000, 1, chord);
    double worst = 0;
    for (size_t i = 0; i < o.l.size(); ++i)
        worst = std::max (worst, std::abs (double (o.l[i]) - chord (double (i) / 48000)));
    CHECK (worst < 1e-6);
    PluginProcessor q;
    q.prepareToPlay (48000, 256);
    CHECK (db (run (q, 48000, 2, [] (double) { return 0.0f; }).l, 0, 1.9) < -120);
}

TEST_CASE ("The wheel and the parameter switch the speed; the horn is quicker than the drum")
{
    PluginProcessor p;
    p.prepareToPlay (48000, 256);
    run (p, 48000, 1, chord);
    CHECK (std::abs (p.rotary().hornTurns() - 40.3) < 1);
    run (p, 48000, 1, chord, 256, 0.0);
    CHECK (p.rotary().hornTurns() > 400);
    CHECK (p.rotary().drumTurns() < 200);
    run (p, 48000, 20, chord);
    CHECK (std::abs (p.rotary().drumTurns() - 357.3) < 5);
    run (p, 48000, 0.1, chord, 256, 0.0, 20);
    run (p, 48000, 10, chord);
    CHECK (std::abs (p.rotary().hornTurns() - 40.3) < 1);
    set (p, ids::speed, 2);
    run (p, 48000, 15, chord);
    CHECK (p.rotary().hornTurns() < 1);
}

TEST_CASE ("Nothing clicks: the wheel, the amplifier, the microphones")
{
    for (const auto& [id, value] : std::vector<std::pair<const char*, float>> { { ids::speed, 1.0f }, { ids::ampOn, 0.0f }, { ids::distance, 60.0f }, { ids::drive, 100.0f }, { ids::output, -20.0f }, { ids::model, 1.0f }, { ids::model, 2.0f } })
    {
        PluginProcessor p;
        p.prepareToPlay (48000, 256);
        const auto sine = [] (double t) { return float (0.2 * std::sin (2 * 3.14159265358979 * 220 * t)); };
        const auto before = run (p, 48000, 2, sine);
        set (p, id, value);
        const auto after = run (p, 48000, 1, sine);
        INFO (id);
        WARN (id << ": " << jump (before.l, 48000, 95000) << " before, " << jump (after.l, 2, 40000) << " after");
        const auto settled = run (p, 48000, 1, sine); // a harder drive bends the sine for good
        CHECK (jump (after.l, 2, 40000) < 2.0 * std::max (jump (before.l, 48000, 95000), jump (settled.l, 2, 47000)));
    }
}

TEST_CASE ("Every model turns at its speed, and Calf's comes back from the others' at the speed chosen")
{
    PluginProcessor p;
    p.prepareToPlay (48000, 256);
    run (p, 48000, 1, chord);
    set (p, ids::model, 2);
    run (p, 48000, 1, chord);
    CHECK (std::abs (p.rotary().hornTurns() - 48) < 1);
    set (p, ids::speed, 1);
    run (p, 48000, 4, chord);
    CHECK (std::abs (p.rotary().hornTurns() - 400) < 2);
    set (p, ids::model, 0);
    run (p, 48000, 0.2, chord);
    CHECK (p.rotary().hornTurns() > 400); // it turned unheard
    set (p, ids::speed, 2);
    run (p, 48000, 0.5, chord);
    set (p, ids::model, 2);
    run (p, 48000, 6, chord);
    CHECK (p.rotary().hornTurns() < 1);
}

TEST_CASE ("Speeding up and slowing down have their own times, in every model")
{
    for (const float model : { 0.0f, 2.0f })
    {
        auto seconds = [model] (float up, float down, bool faster) // until the horn is nine tenths of the way
        {
            PluginProcessor p;
            set (p, ids::model, model);
            set (p, ids::ramp, up);
            set (p, ids::rampDown, down);
            set (p, ids::speed, faster ? 0.0f : 1.0f);
            p.prepareToPlay (48000, 256);
            run (p, 48000, 0.1, chord);
            const double from = p.rotary().hornTurns(), to = faster ? (model == 0 ? 423.4 : 400.0) : (model == 0 ? 40.3 : 48.0);
            set (p, ids::speed, faster ? 1.0f : 0.0f);
            double s = 0;
            while (s < 20 && std::abs (p.rotary().hornTurns() - to) > 0.1 * std::abs (from - to))
                run (p, 48000, 512.0 / 48000, chord), s += 512.0 / 48000;
            return s;
        };
        const double up = seconds (100, 100, true), down = seconds (100, 100, false), slowUp = seconds (400, 100, true), slowDown = seconds (100, 400, false);
        WARN ("model " << model << ": horn up " << up << " s, down " << down << " s; at 400 %: up " << slowUp << ", down " << slowDown);
        CHECK (std::abs (slowUp / up - 4) < 0.4);
        CHECK (std::abs (slowDown / down - 4) < 0.4);
        CHECK (std::abs (seconds (100, 400, true) - up) < 0.05);
        CHECK (std::abs (seconds (400, 100, false) - down) < 0.05);
    }
}

TEST_CASE ("Speeds between slow and fast lie in even ratios, in every model")
{
    for (const auto model : { Rotary::LazyWheel, Rotary::Calf })
    {
        Rotary r;
        r.prepare (48000, Rotary::Slow, model);
        r.setAmp (false, 0.5f);
        r.setMicrophones (42, 1);
        r.setBalance (0, 0.15f);
        auto settled = [&] (float at)
        {
            float in[64], left[64], right[64];
            r.setSpeedBetween (at);
            for (int i = 0; i < 48000 * 25 / 64; ++i)
            {
                std::fill (in, in + 64, 0.0f);
                r.process (in, left, right, 64);
            }
            return r.hornTurns();
        };
        const double slow = settled (0), half = settled (0.5f), fast = settled (1), back = settled (0.5f), again = settled (0);
        WARN ("horn: " << slow << ", " << half << ", " << fast << " turns a minute");
        CHECK (std::abs (half / std::sqrt (slow * fast) - 1) < 0.02);
        CHECK (std::abs (back / half - 1) < 0.02);
        CHECK (std::abs (again / slow - 1) < 0.02);
    }
}

TEST_CASE ("The state comes back")
{
    PluginProcessor p, q;
    set (p, ids::drive, 80);
    set (p, ids::speed, 1);
    juce::MemoryBlock m;
    p.getStateInformation (m);
    q.setStateInformation (m.getData(), int (m.getSize()));
    CHECK (std::abs (q.state.getRawParameterValue (ids::drive)->load() - 80) < 0.1f);
    CHECK (q.state.getRawParameterValue (ids::speed)->load() == 1);
}

TEST_CASE ("A picture of the panel", "[.snapshot]")
{
    PluginProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
    juce::FileOutputStream f (juce::File (juce::SystemStats::getEnvironmentVariable ("TOMMY_OUT", ".")).getChildFile ("leslie.png"));
    f.setPosition (0);
    f.truncate();
    CHECK (juce::PNGImageFormat().writeImageToStream (image, f));
}

// a file through the plug-in: LESLIE_IN, LESLIE_OUT (stereo WAV), fast from 4 s to LESLIE_SLOW_AT (9 s). Tests "[.file]"
TEST_CASE ("A file through the cabinet", "[.file]")
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (juce::File (juce::SystemStats::getEnvironmentVariable ("LESLIE_IN", {}))));
    REQUIRE (in != nullptr);
    juce::AudioBuffer<float> b (2, int (in->lengthInSamples));
    in->read (&b, 0, b.getNumSamples(), 0, true, true);
    PluginProcessor p;
    set (p, ids::model, float (juce::SystemStats::getEnvironmentVariable ("LESLIE_MODEL", "0").getIntValue()));
    set (p, ids::ampOn, juce::SystemStats::getEnvironmentVariable ("LESLIE_AMP", "1").getFloatValue());
    const double slowAt = juce::SystemStats::getEnvironmentVariable ("LESLIE_SLOW_AT", "9").getDoubleValue();
    p.prepareToPlay (in->sampleRate, 256);
    for (int at = 0; at < b.getNumSamples(); at += 256)
    {
        juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), 2, at, juce::jmin (256, b.getNumSamples() - at));
        set (p, ids::speed, at > 4 * in->sampleRate && at < slowAt * in->sampleRate ? 1.0f : 0.0f);
        juce::MidiBuffer none;
        p.processBlock (part, none);
    }
    juce::File file (juce::SystemStats::getEnvironmentVariable ("LESLIE_OUT", {}));
    file.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> out (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), in->sampleRate, 2, 24, {}, 0));
    REQUIRE (out != nullptr);
    CHECK (out->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()));
}

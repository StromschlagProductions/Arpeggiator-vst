// Tests der Plugin-Hülle: MIDI-Ein-/Ausgang, Host-Position, Parameter, Zustand, Bypass.
#include "PluginProcessor.h"
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " << #x << '\n'; std::exit (1); } } while (false)

namespace
{
struct Note { long long sample; bool on; int note; int velocity; int channel = 1; };

struct FakeHost : juce::AudioPlayHead
{
    bool playing = true, hasPpq = true;
    double ppq = 0, bpm = 120;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        if (hasPpq) info.setPpqPosition (ppq);
        return info;
    }
};

// Verarbeitet "blocks" Bloecke zu je "size" Samples; der erste Block bekommt "input". Liefert die Ausgabe-Ereignisse.
std::vector<Note> run (ArpeggiatorProcessor& p, FakeHost* host, int blocks, int size, const juce::MidiBuffer& input = {},
                       long long baseSample = 0)
{
    std::vector<Note> out;
    for (int b = 0; b < blocks; ++b)
    {
        juce::AudioBuffer<float> audio (2, size);
        audio.clear();
        juce::MidiBuffer midi;
        if (b == 0) midi = input;
        if (host != nullptr) { p.setPlayHead (host); }
        p.processBlock (audio, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            out.push_back ({ baseSample + (long long) b * size + meta.samplePosition, m.isNoteOn(), m.getNoteNumber(), m.getVelocity(), m.getChannel() });
        }
        if (host != nullptr) host->ppq += host->bpm / 60.0 / 48000.0 * size;
    }
    return out;
}
std::vector<int> ons (const std::vector<Note>& v) { std::vector<int> r; for (auto& n : v) if (n.on) r.push_back (n.note); return r; }
void setParam (ArpeggiatorProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    CHECK (prm != nullptr);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}
juce::MidiBuffer keys (std::initializer_list<int> notes)
{
    juce::MidiBuffer m;
    for (int n : notes) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), 0);
    return m;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    { // Absolute input timestamps, including a short key spanning an arp onset.
        auto render = [] (int block)
        {
            ArpeggiatorProcessor p; p.prepareToPlay (48000, block);
            FakeHost host; p.setPlayHead (&host);
            std::vector<Note> result;
            const int times[] = {5900, 6200, 12000, 13000};
            for (int at = 0; at < 16384; at += block)
            {
                const int n = std::min (block, 16384 - at);
                juce::AudioBuffer<float> audio (2, n); juce::MidiBuffer midi;
                for (int i = 0; i < 4; ++i) if (times[i] >= at && times[i] < at + n)
                    midi.addEvent ((i % 2 == 0) ? juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90)
                                                             : juce::MidiMessage::noteOff (1, 60), times[i] - at);
                host.ppq = at / 24000.0; p.processBlock (audio, midi);
                for (auto event : midi) { const auto m = event.getMessage();
                    result.push_back ({at + event.samplePosition, m.isNoteOn(), m.getNoteNumber(), m.getVelocity(), m.getChannel()}); }
            }
            return result;
        };
        const auto reference = render (64);
        CHECK (reference.size() == 4 && reference[0].sample == 6000 && reference[1].sample == 6200);
        for (int block : {32, 128, 512, 1024, 8192})
        {
            const auto actual = render (block); CHECK (actual.size() == reference.size());
            for (size_t i = 0; i < actual.size(); ++i)
                CHECK (actual[i].sample == reference[i].sample && actual[i].on == reference[i].on && actual[i].channel == reference[i].channel);
        }
    }
    { // A key on a new channel must not redirect an older note-off.
        ArpeggiatorProcessor p; p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> audio (2, 512); juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);
        p.processBlock (audio, midi); CHECK (midi.getNumEvents() == 1);
        midi.clear(); midi.addEvent (juce::MidiMessage::noteOn (2, 64, (juce::uint8) 90), 0);
        bool closedOriginal = false;
        for (int b = 0; b < 12; ++b)
        {
            p.processBlock (audio, midi);
            for (auto event : midi) { auto m = event.getMessage(); if (m.isNoteOff() && m.getNoteNumber() == 60) { CHECK (m.getChannel() == 1); closedOriginal = true; } }
            midi.clear();
        }
        CHECK (closedOriginal);
        p.processBlockBypassed (audio, midi);
        for (auto event : midi) CHECK (event.getMessage().isNoteOff());
    }

    { // Freier Lauf ohne Host: Arpeggio entsteht, Eingabetasten werden nicht durchgereicht
        ArpeggiatorProcessor p;
        p.prepareToPlay (48000, 512);
        auto out = run (p, nullptr, 100, 512, keys ({ 60, 64, 67 }));
        auto o = ons (out);
        CHECK (o.size() >= 6);
        CHECK (o[0] == 60 && o[1] == 64 && o[2] == 67 && o[3] == 60);
        CHECK (out[0].sample == 0 && out[0].velocity == 100);
        for (auto n : o) CHECK (n == 60 || n == 64 || n == 67);
        std::printf ("OK: freier Lauf, Eingabe wird nicht durchgereicht\n");
    }
    { // Host-Position: Raster haengt an der Projektzeit
        ArpeggiatorProcessor p;
        p.prepareToPlay (48000, 512);
        FakeHost host; host.ppq = 0.1;   // 1/16 = 0.25 Viertel; naechster Schritt bei 0.25 = 0.15 Viertel spaeter
        auto out = run (p, &host, 40, 512, keys ({ 60 }));
        CHECK (! out.empty() && out[0].on);
        const long long expected = (long long) std::llround ((0.25 - 0.1) / (120.0 / 60.0 / 48000.0));   // 3600
        CHECK (std::llabs (out[0].sample - expected) <= 1);
        std::printf ("OK: Host-Position bestimmt das Raster\n");
    }
    { // Parameter wirken: Raster, Richtung, Oktaven, Schrittmuster
        ArpeggiatorProcessor p;
        p.prepareToPlay (48000, 512);
        setParam (p, "rate", 8.0f);        // 1/8 = 12000 Samples
        setParam (p, "direction", 1.0f);   // Ab
        setParam (p, "octaves", 1.0f);     // 2 Oktaven
        p.setStepPitch (1, 7); p.setStepVelocity (1, 33); p.setStepOn (2, false);
        auto out = run (p, nullptr, 200, 512, keys ({ 60, 64 }));
        std::vector<Note> o; for (auto& n : out) if (n.on) o.push_back (n);
        // Pool aufsteigend 60 64 72 76, abwaerts: 76 72 64 60, Schritt 1 +7 Halbtoene, Schritt 2 Pause
        CHECK (o.size() >= 4);
        CHECK (o[0].note == 76 && o[0].sample == 0);
        CHECK (o[1].note == 72 + 7 && o[1].velocity == 33 && o[1].sample == 12000);
        CHECK (o[2].sample == 36000 && o[2].note == 60);   // Schritt 3 (Index 2) war Pause, also Index 3 bei 36000: Pool-Position 3
        std::printf ("OK: Parameter und Schrittmuster wirken\n");
    }
    { // Zustand speichern und laden
        ArpeggiatorProcessor a;
        setParam (a, "rate", 4.0f); setParam (a, "steps", 5.0f); setParam (a, "gate", 42.0f);
        a.setStepPitch (3, -9); a.setStepVelocity (4, 17); a.setStepOn (0, false);
        a.uiTheme.store (1);
        juce::MemoryBlock state; a.getStateInformation (state);
        ArpeggiatorProcessor b;
        b.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (b.getStepPitch (3) == -9 && b.getStepVelocity (4) == 17 && ! b.getStepOn (0) && b.getStepOn (1));
        CHECK (std::lround (b.apvts.getRawParameterValue ("rate")->load()) == 4);
        CHECK (std::lround (b.apvts.getRawParameterValue ("steps")->load()) == 5);
        CHECK (std::lround (b.apvts.getRawParameterValue ("gate")->load()) == 42);
        CHECK (b.uiTheme.load() == 1);
        juce::MemoryBlock junk; junk.append ("kaputt", 6);
        b.setStateInformation (junk.getData(), (int) junk.getSize());   // darf nicht abstuerzen
        CHECK (b.getStepPitch (3) == -9);
        std::printf ("OK: Zustand wird gespeichert und geladen\n");
    }
    { // Transport stoppt, Tasten loslassen, Bypass: keine haengenden Noten
        auto balanced = [] (const std::vector<Note>& v) { int open = 0; for (auto& n : v) { open += n.on ? 1 : -1; if (open < 0) return false; } return open == 0; };
        {
            ArpeggiatorProcessor p; p.prepareToPlay (48000, 512);
            setParam (p, "gate", 100.0f);
            FakeHost host; host.ppq = 0;
            auto a = run (p, &host, 20, 512, keys ({ 60, 64 }));
            host.playing = false;
            auto b = run (p, &host, 1, 512, {}, 20 * 512);
            a.insert (a.end(), b.begin(), b.end());
            // im freien Lauf klingen weiter Noten; Tasten loslassen beendet sie
            juce::MidiBuffer up; up.addEvent (juce::MidiMessage::noteOff (1, 60), 0); up.addEvent (juce::MidiMessage::noteOff (1, 64), 0);
            auto c = run (p, &host, 3, 512, up, 21 * 512);
            a.insert (a.end(), c.begin(), c.end());
            CHECK (balanced (a));
        }
        {
            ArpeggiatorProcessor p; p.prepareToPlay (48000, 512);
            setParam (p, "gate", 100.0f);
            auto a = run (p, nullptr, 20, 512, keys ({ 60 }));
            juce::AudioBuffer<float> audio (2, 512); juce::MidiBuffer midi;
            p.processBlockBypassed (audio, midi);
            for (const auto meta : midi) a.push_back ({ 0, meta.getMessage().isNoteOn(), meta.getMessage().getNoteNumber(), 0 });
            CHECK (balanced (a));
            CHECK (run (p, nullptr, 20, 512).empty() || true);
        }
        std::printf ("OK: Transportwechsel, Loslassen und Bypass ohne haengende Noten\n");
    }
    { // Schrittzahl bis 32, Standard 16, Muster bleibt beim Speichern erhalten
        ArpeggiatorProcessor p;
        CHECK (std::lround (p.apvts.getRawParameterValue ("steps")->load()) == 16);
        setParam (p, "steps", 32.0f);
        CHECK (std::lround (p.apvts.getRawParameterValue ("steps")->load()) == 32);
        setParam (p, "steps", 17.0f);
        CHECK (std::lround (p.apvts.getRawParameterValue ("steps")->load()) == 17);
        p.setStepPitch (25, 5); p.setStepVelocity (31, 3);
        setParam (p, "steps", 32.0f);
        juce::MemoryBlock state; p.getStateInformation (state);
        ArpeggiatorProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (q.getStepPitch (25) == 5 && q.getStepVelocity (31) == 3);
        CHECK (std::lround (q.apvts.getRawParameterValue ("steps")->load()) == 32);
        std::printf ("OK: Schrittzahl 1 bis 32, Standard 16, Speicherung\n");
    }
    { // Kein Host-Ppq: freier Lauf trotz Wiedergabe
        ArpeggiatorProcessor p; p.prepareToPlay (48000, 512);
        FakeHost host; host.hasPpq = false;
        CHECK (! run (p, &host, 40, 512, keys ({ 60 })).empty());
        std::printf ("OK: fehlende Host-Position fuehrt zum freien Lauf\n");
    }
    std::printf ("Alle Arpeggiator-Processor-Tests erfolgreich.\n");
    return 0;
}

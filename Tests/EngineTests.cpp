// Tests des Arpeggiator-Kerns ohne JUCE (laufen auch mit Speicher- und Fehlerpruefern unter Linux).
#include "TestSupport.h"
#include "ArpEngine.h"
#include <vector>

using namespace arp;
struct Abs { long long sample; bool on; int note; int velocity; };

// Rechnet einen Abschnitt in Bloecken durch und liefert die Ereignisse mit absoluter Position.
static std::vector<Abs> run (Engine& e, const Params& p, double startPpq, double bpm, double sr, int total, int block,
                             long long baseSample = 0)
{
    std::vector<Abs> all;
    const double pps = bpm / 60.0 / sr;
    static Event out[kMaxEvents];
    for (int done = 0; done < total; done += block)
    {
        const int n = std::min (block, total - done);
        int count;
        { NoAllocations guard; count = e.process (p, startPpq + pps * done, pps, n, out); }
        for (int i = 0; i < count; ++i) all.push_back ({ baseSample + done + out[i].sample, out[i].on, out[i].note, out[i].velocity });
    }
    return all;
}
static std::vector<int> ons (const std::vector<Abs>& v)
{
    std::vector<int> r;
    for (auto& e : v) if (e.on) r.push_back (e.note);
    return r;
}
static Engine chord (std::initializer_list<int> notes)
{
    Engine e; e.reset();
    for (int n : notes) e.noteOn (n);
    return e;
}
static bool same (const std::vector<int>& a, std::initializer_list<int> b)
{ return a.size() >= b.size() && std::equal (b.begin(), b.end(), a.begin()); }

int main()
{
    NoDenormals nd;
    const double sr = 48000, bpm = 120;   // 1/4 = 24000 Samples, 1/8 = 12000, 1/16 = 6000

    { // Aufwaerts, Raster und Ereigniszeitpunkte
        Params p; p.rate = 11;   // 1/16
        auto e = chord ({ 67, 60, 64 });
        auto ev = run (e, p, 0.0, bpm, sr, 48000, 512);
        CHECK (same (ons (ev), { 60, 64, 67, 60, 64, 67, 60, 64 }));
        std::vector<long long> at; for (auto& x : ev) if (x.on) at.push_back (x.sample);
        CHECK (at[0] == 0 && at[1] == 6000 && at[2] == 12000 && at[7] == 42000);
        std::printf ("OK: Aufwaerts, Raster 1/16 sample-genau\n");
    }
    { // Alle Raster und Tempo-Faktoren
        struct C { int rate; TempoMode t; long long gap; };
        const C cs[] = { { 0, TempoMode::normal, 96000 }, { 2, TempoMode::normal, 48000 }, { 5, TempoMode::normal, 24000 },
                         { 3, TempoMode::normal, 32000 }, { 4, TempoMode::normal, 36000 }, { 8, TempoMode::normal, 12000 },
                         { 9, TempoMode::normal, 8000 }, { 6, TempoMode::normal, 16000 }, { 12, TempoMode::normal, 4000 },
                         { 13, TempoMode::normal, 3000 }, { 5, TempoMode::doubled, 12000 }, { 5, TempoMode::halved, 48000 } };
        for (auto c : cs)
        {
            Params p; p.rate = c.rate; p.tempo = c.t;
            auto e = chord ({ 60 });
            auto ev = run (e, p, 0.0, bpm, sr, int (c.gap * 4 + 10), 480);
            std::vector<long long> at; for (auto& x : ev) if (x.on) at.push_back (x.sample);
            CHECK (at.size() >= 4);
            CHECK (at[1] - at[0] == c.gap && at[3] - at[2] == c.gap);
        }
        std::printf ("OK: alle Raster, Triolen, punktierte Werte, Doppel- und Halbtempo\n");
    }
    { // Richtungen
        Params p;
        p.direction = Direction::down;
        { auto e = chord ({ 60, 64, 67 }); CHECK (same (ons (run (e, p, 0, bpm, sr, 48000, 480)), { 67, 64, 60, 67, 64, 60 })); }
        p.direction = Direction::upDown;
        { auto e = chord ({ 60, 64, 67 }); CHECK (same (ons (run (e, p, 0, bpm, sr, 60000, 480)), { 60, 64, 67, 64, 60, 64, 67, 64 })); }
        p.direction = Direction::downUp;
        { auto e = chord ({ 60, 64, 67 }); CHECK (same (ons (run (e, p, 0, bpm, sr, 60000, 480)), { 67, 64, 60, 64, 67, 64, 60 })); }
        p.direction = Direction::order;
        { auto e = chord ({ 67, 60, 64 }); CHECK (same (ons (run (e, p, 0, bpm, sr, 48000, 480)), { 67, 60, 64, 67, 60, 64 })); }
        p.direction = Direction::up; p.octaves = 2;
        { auto e = chord ({ 60, 64, 67 }); CHECK (same (ons (run (e, p, 0, bpm, sr, 60000, 480)), { 60, 64, 67, 72, 76, 79, 60 })); }
        p.octaves = 1;
        { auto e = chord ({ 60 }); p.direction = Direction::upDown; CHECK (same (ons (run (e, p, 0, bpm, sr, 30000, 480)), { 60, 60, 60 })); }
        std::printf ("OK: Auf, Ab, Auf/Ab, Ab/Auf, Reihenfolge, Oktaven, einzelne Taste\n");
    }
    { // Zufall: reproduzierbar, nutzt alle Toene, andere Folge bei anderem Startwert
        Params p; p.direction = Direction::random; p.rate = 13;
        auto e1 = chord ({ 60, 64, 67, 71 }); auto a = ons (run (e1, p, 0, bpm, sr, 96000, 100));
        auto e2 = chord ({ 60, 64, 67, 71 }); auto b = ons (run (e2, p, 0, bpm, sr, 96000, 733));
        CHECK (a == b && a.size() > 20);
        bool seen[4] = {};
        for (int n : a) for (int i = 0; i < 4; ++i) if (n == 60 + (i == 0 ? 0 : i == 1 ? 4 : i == 2 ? 7 : 11)) seen[i] = true;
        CHECK (seen[0] && seen[1] && seen[2] && seen[3]);
        p.seed = 99; auto e3 = chord ({ 60, 64, 67, 71 }); CHECK (ons (run (e3, p, 0, bpm, sr, 96000, 100)) != a);
        std::printf ("OK: Zufall reproduzierbar\n");
    }
    { // Blockgroesse ist egal, auch mit Schwung
        Params p; p.rate = 11; p.swing = 0.6f; p.gate = 0.5f; p.direction = Direction::upDown;
        auto e1 = chord ({ 60, 64, 67 }); auto e2 = chord ({ 60, 64, 67 }); auto e3 = chord ({ 60, 64, 67 });
        auto a = run (e1, p, 0.37, bpm, sr, 200000, 64), b = run (e2, p, 0.37, bpm, sr, 200000, 1024), c = run (e3, p, 0.37, bpm, sr, 200000, 7);
        auto eq = [] (const std::vector<Abs>& x, const std::vector<Abs>& y)
        { if (x.size() != y.size()) return false; for (size_t i = 0; i < x.size(); ++i) if (x[i].sample != y[i].sample || x[i].on != y[i].on || x[i].note != y[i].note) return false; return true; };
        CHECK (eq (a, b) && eq (a, c) && a.size() > 40);
        std::printf ("OK: gleiches Ergebnis bei Bloecken von 7 bis 1024 Samples\n");
    }
    { // Gate und Schwung
        Params p; p.rate = 8; p.gate = 0.5f;   // 1/8 = 12000 Samples
        auto e = chord ({ 60 });
        auto ev = run (e, p, 0, bpm, sr, 60000, 480);
        CHECK (ev[0].on && ev[0].sample == 0 && ! ev[1].on && ev[1].sample == 6000);
        p.swing = 0.5f; p.gate = 1.0f;
        auto e2 = chord ({ 60 }); auto sw = run (e2, p, 0, bpm, sr, 60000, 480);
        std::vector<long long> at, off; for (auto& x : sw) (x.on ? at : off).push_back (x.sample);
        CHECK (at[0] == 0 && at[1] == 12000 + 3000 && at[2] == 24000);   // jeder zweite Schritt um 25 % der Laenge spaeter
        CHECK (off[0] == 12000 + 3000 - 0 || off[0] <= at[1]);           // Ton endet spaetestens beim naechsten Einsatz
        // gleicher Ton nacheinander: Note-aus kommt immer vor dem naechsten Note-an
        int open = 0; for (auto& x : sw) { open += x.on ? 1 : -1; CHECK (open >= 0 && open <= 1); }
        std::printf ("OK: Gate, Schwung, kein Ueberlappen gleicher Toene\n");
    }
    { // Schrittmuster: Tonhoehe, Velocity, Pause, Laenge
        Params p; p.steps = 4; p.rate = 11;
        p.pattern[0].pitch = 0;  p.pattern[0].velocity = 120;
        p.pattern[1].pitch = 12; p.pattern[1].velocity = 40;
        p.pattern[2].on = false;
        p.pattern[3].pitch = -7; p.pattern[3].velocity = 77;
        auto e = chord ({ 60 });
        auto ev = run (e, p, 0, bpm, sr, 48000, 480);
        std::vector<Abs> o; for (auto& x : ev) if (x.on) o.push_back (x);
        CHECK (o.size() == 6);   // 8 Schritte, davon 2 Pausen
        CHECK (o[0].note == 60 && o[0].velocity == 120);
        CHECK (o[1].note == 72 && o[1].velocity == 40 && o[1].sample == 6000);
        CHECK (o[2].note == 53 && o[2].velocity == 77 && o[2].sample == 18000);
        CHECK (o[3].note == 60 && o[3].sample == 24000);
        p.pattern[1].pitch = 100; p.pattern[3].pitch = -100;
        auto e2 = chord ({ 60 }); auto ev2 = run (e2, p, 0, bpm, sr, 24000, 480);
        for (auto& x : ev2) CHECK (x.note >= 0 && x.note <= 127);
        std::printf ("OK: Schrittmuster mit Tonhoehe, Velocity, Pause und Laenge\n");
    }
    { // Tasten loslassen: sofort Ruhe; Oktaven ueber 127 entfallen
        Params p; p.rate = 5; p.gate = 1.0f;
        auto e = chord ({ 60 });
        run (e, p, 0, bpm, sr, 30000, 480);
        e.noteOff (60);
        auto ev = run (e, p, 30000.0 / 24000.0, bpm, sr, 4800, 480, 30000);
        CHECK (ev.size() == 1 && ! ev[0].on && ev[0].sample == 30000);
        CHECK (run (e, p, 2.0, bpm, sr, 48000, 480).empty());
        p.octaves = 4; auto hi = chord ({ 120, 125 });
        for (int n : ons (run (hi, p, 0, bpm, sr, 96000, 480))) CHECK (n <= 127);
        std::printf ("OK: Loslassen beendet Toene, Hoehenbegrenzung\n");
    }
    { // Sprung rueckwaerts und Schleife: keine haengenden Noten
        Params p; p.rate = 11; p.gate = 1.0f;
        auto e = chord ({ 60, 64 });
        auto first = run (e, p, 5.0, bpm, sr, 30000, 480);
        auto second = run (e, p, 1.0, bpm, sr, 24000, 480, 30000);
        int open = 0; for (auto& x : first) open += x.on ? 1 : -1;
        for (auto& x : second) open += x.on ? 1 : -1;
        std::vector<Abs> all = first; all.insert (all.end(), second.begin(), second.end());
        e.noteOff (60); e.noteOff (64);
        auto end = run (e, p, 2.0, bpm, sr, 480, 480, 60000);
        for (auto& x : end) open += x.on ? 1 : -1;
        CHECK (open == 0);
        CHECK (ons (second)[0] == 60);   // bei Position 1.0 beginnt das Muster wieder mit dem ersten Ton
        std::printf ("OK: Sprung und Schleife ohne haengende Noten\n");
    }
    { // Schrittzahl: 17 Schritte (Umbruch nach dem 17.), 32 Schritte, Standard 16
        static_assert (kDefaultSteps == 16 && kMaxSteps == 32, "Standardwerte");
        Params p; p.steps = 17; p.rate = 11; p.gate = 1.0f;
        for (int i = 0; i < kMaxSteps; ++i) p.pattern[(size_t) i] = { true, 0, 100 };
        p.pattern[16].pitch = 5;   // 17. Schritt
        auto e = chord ({ 60 });
        auto ev = run (e, p, 0, bpm, sr, 6000 * 40, 480);
        std::vector<Abs> on; for (auto& x : ev) if (x.on) on.push_back (x);
        CHECK (on.size() >= 36);
        CHECK (on[16].note == 65 && on[17].note == 60);          // 17. Schritt +5, dann wieder Schritt 1
        CHECK (on[17].sample == 17 * 6000);
        Params q; q.steps = 32; q.rate = 11; q.gate = 1.0f;
        for (int i = 0; i < kMaxSteps; ++i) q.pattern[(size_t) i] = { true, i == 31 ? 7 : 0, 100 };
        auto f = chord ({ 60 });
        auto ev2 = run (f, q, 0, bpm, sr, 6000 * 34, 480);
        std::vector<Abs> on2; for (auto& x : ev2) if (x.on) on2.push_back (x);
        CHECK (on2[31].note == 67 && on2[32].note == 60 && on2[32].sample == 32 * 6000);
        std::printf ("OK: 17 und 32 Schritte, Umbruch korrekt\n");
    }
    { // flush
        Params p; p.rate = 11; p.gate = 1.0f;
        auto e = chord ({ 60 });
        run (e, p, 0, bpm, sr, 3000, 480);
        Event out[kMaxEvents];
        CHECK (e.flush (out) == 1 && ! out[0].on && out[0].note == 60);
        CHECK (e.flush (out) == 0);
        std::printf ("OK: flush\n");
    }
    { // Aufgabe fuer Dauerlauf: viele Bloecke mit wechselnden Tasten ohne Speicherzuteilung
        Params p; p.direction = Direction::random; p.rate = 14; p.tempo = TempoMode::doubled; p.swing = 0.3f;
        Engine e; e.reset();
        Event out[kMaxEvents];
        double ppq = 0; const double pps = 300.0 / 60.0 / sr;
        for (int i = 0; i < 20000; ++i)
        {
            if (i % 50 == 0) e.noteOn (40 + (i / 50) % 30);
            if (i % 70 == 0) e.noteOff (40 + (i / 70) % 30);
            NoAllocations guard;
            const int c = e.process (p, ppq, pps, 128, out);
            CHECK (c >= 0 && c < kMaxEvents);
            ppq += pps * 128;
        }
        std::printf ("OK: Dauerlauf ohne Speicherzuteilung\n");
    }
    { // A long block must retire old notes before scheduling new ones.
        Params p; p.rate = 14; p.tempo = TempoMode::doubled;
        auto a = chord ({60}), b = chord ({60});
        const auto small = run (a, p, 0, 999, 48000, 8192, 64);
        const auto large = run (b, p, 0, 999, 48000, 8192, 8192);
        CHECK (small.size() == large.size() && ons (small).size() == 69);
        for (size_t i = 0; i < small.size(); ++i)
            CHECK (small[i].sample == large[i].sample && small[i].on == large[i].on && small[i].note == large[i].note);
    }
    { // Held and sounding ownership include the MIDI channel.
        Engine e; Params p; Event out[kMaxEvents];
        e.noteOn (60, 1); e.noteOn (60, 2); CHECK (e.getHeldCount() == 2);
        e.noteOff (60, 1); CHECK (e.getHeldCount() == 1);
        int n = e.process (p, 0, 120.0 / 60 / 48000, 512, out);
        CHECK (n == 1 && out[0].on && out[0].channel == 2);
        e.noteOn (64, 3);
        n = e.flush (out); CHECK (n == 1 && ! out[0].on && out[0].channel == 2);
        e.clearHeld (3); CHECK (e.getHeldCount() == 1);
        e.clearHeld (2); CHECK (e.getHeldCount() == 0);
    }
    std::printf ("Alle Arpeggiator-Kerntests erfolgreich.\n");
    return 0;
}

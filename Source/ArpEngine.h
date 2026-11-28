#pragma once
// Arpeggiator-Kern ohne JUCE: deterministisch, ohne Speicherzuteilung im Audio-Thread.
// Alle Notenzeitpunkte werden aus der Projektposition (in Vierteln) berechnet. Dadurch
// stimmt das Muster nach Sprüngen und Schleifen sofort wieder mit dem Raster überein.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace arp
{
constexpr int kMaxSteps = 32;
constexpr int kDefaultSteps = 16;
constexpr int kMaxHeld = 16;
constexpr int kMaxOctaves = 4;
constexpr int kMaxPool = kMaxHeld * kMaxOctaves;
constexpr int kMaxSounding = 64;
constexpr int kMaxEvents = 512;

struct RateInfo { const char* name; double beats; };   // beats = Länge in Vierteln
inline constexpr RateInfo kRates[] = {
    { "1/1", 4.0 },       { "1/2.", 3.0 },      { "1/2", 2.0 },       { "1/2T", 4.0 / 3.0 },
    { "1/4.", 1.5 },      { "1/4", 1.0 },       { "1/4T", 2.0 / 3.0 },
    { "1/8.", 0.75 },     { "1/8", 0.5 },       { "1/8T", 1.0 / 3.0 },
    { "1/16.", 0.375 },   { "1/16", 0.25 },     { "1/16T", 1.0 / 6.0 },
    { "1/32", 0.125 },    { "1/32T", 1.0 / 12.0 } };
constexpr int kNumRates = int (sizeof (kRates) / sizeof (kRates[0]));
constexpr int kDefaultRate = 11;   // 1/16

enum class Direction { up = 0, down, upDown, downUp, random, order };
enum class TempoMode { normal = 0, doubled, halved };
constexpr int kNumDirections = 6;

struct Step
{
    bool on = true;
    int pitch = 0;        // Halbtöne zur gespielten Note, -24 ... +24
    int velocity = 100;   // 1 ... 127
};

struct Params
{
    int rate = kDefaultRate;
    TempoMode tempo = TempoMode::normal;
    Direction direction = Direction::up;
    int octaves = 1;
    float gate = 0.8f;    // Anteil der Schrittlänge
    float swing = 0.0f;   // 0 ... 1, verschiebt jeden zweiten Schritt
    int steps = kDefaultSteps;
    uint32_t seed = 0x41727067u;
    std::array<Step, kMaxSteps> pattern {};
};

struct Event { int sample = 0; bool on = false; int note = 0; int velocity = 0; };

inline int clampInt (int v, int lo, int hi) { return std::min (hi, std::max (lo, v)); }
inline int64_t posMod (int64_t a, int64_t n) { const int64_t r = a % n; return r < 0 ? r + n : r; }
inline uint64_t mix (uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

inline double stepLength (const Params& p)
{
    double len = kRates[clampInt (p.rate, 0, kNumRates - 1)].beats;
    if (p.tempo == TempoMode::doubled) len *= 0.5;
    else if (p.tempo == TempoMode::halved) len *= 2.0;
    return len;
}

class Engine
{
public:
    void reset() { heldCount = 0; soundingCount = 0; haveExpected = false; lastStep = -1; nextOrder = 0; }

    void noteOn (int note)
    {
        if (note < 0 || note > 127) return;
        for (int i = 0; i < heldCount; ++i) if (held[(size_t) i].note == note) return;
        if (heldCount >= kMaxHeld) return;
        held[(size_t) heldCount++] = { note, nextOrder++ };
    }
    void noteOff (int note)
    {
        for (int i = 0; i < heldCount; ++i)
            if (held[(size_t) i].note == note)
            {
                for (int j = i; j + 1 < heldCount; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --heldCount;
                return;
            }
    }
    void clearHeld() { heldCount = 0; }
    int getHeldCount() const { return heldCount; }
    int getLastStep() const { return lastStep; }

    // Beendet alle klingenden Noten sofort (Transportwechsel, Bypass, Zurücksetzen).
    int flush (Event* out)
    {
        int count = 0;
        for (int i = 0; i < soundingCount; ++i)
            out[count++] = { 0, false, sounding[(size_t) i].note, 0 };
        soundingCount = 0;
        haveExpected = false;
        lastStep = -1;
        return count;
    }

    // Schreibt die Ereignisse des Blocks nach out (Platz für kMaxEvents) und gibt ihre Zahl zurück,
    // sortiert nach Zeit; bei gleicher Zeit stehen Note-aus vor Note-an.
    int process (const Params& p, double startPpq, double ppqPerSample, int numSamples, Event* out)
    {
        int count = 0;
        if (numSamples <= 0 || ppqPerSample <= 0.0) return 0;
        const double a = startPpq;
        const double b = startPpq + ppqPerSample * double (numSamples);

        if (haveExpected && std::abs (a - expectedPpq) > std::max (0.002, 4.0 * ppqPerSample))
            count += flush (out + count);   // Sprung oder Schleife: nichts darf hängen bleiben
        expectedPpq = b;
        haveExpected = true;

        if (heldCount == 0)
        {
            for (int i = 0; i < soundingCount; ++i)
                if (count < kMaxEvents) out[count++] = { 0, false, sounding[(size_t) i].note, 0 };
            soundingCount = 0;
            lastStep = -1;
            return sortEvents (out, count);
        }

        std::array<int, kMaxPool> pool {};
        const int n = buildPool (p, pool);
        const double len = stepLength (p);
        const int steps = clampInt (p.steps, 1, kMaxSteps);
        const double gate = std::min (1.0, std::max (0.02, double (p.gate)));
        const double swing = std::min (1.0, std::max (0.0, double (p.swing)));
        auto startOf = [&] (int64_t k) { return double (k) * len + ((k & 1) ? swing * 0.5 * len : 0.0); };

        for (int64_t k = int64_t (std::floor (a / len)) - 1; startOf (k) < b; ++k)
        {
            const double s = startOf (k);
            if (s < a) continue;
            const int si = int (posMod (k, steps));
            lastStep = si;
            const Step& st = p.pattern[(size_t) si];
            if (! st.on || n == 0 || soundingCount >= kMaxSounding) continue;
            const int note = clampInt (pool[(size_t) poolPosition (p, k, n)] + st.pitch, 0, 127);
            const int sample = clampInt (int (std::llround ((s - a) / ppqPerSample)), 0, numSamples - 1);
            if (count < kMaxEvents) out[count++] = { sample, true, note, clampInt (st.velocity, 1, 127) };
            sounding[(size_t) soundingCount++] = { note, std::min (s + gate * len, startOf (k + 1)) };
        }

        for (int i = 0; i < soundingCount;)
        {
            const double off = sounding[(size_t) i].offPpq;
            if (off < b)
            {
                const int sample = clampInt (int (std::llround ((off - a) / ppqPerSample)), 0, numSamples - 1);
                if (count < kMaxEvents) out[count++] = { sample, false, sounding[(size_t) i].note, 0 };
                sounding[(size_t) i] = sounding[(size_t) --soundingCount];
            }
            else ++i;
        }
        return sortEvents (out, count);
    }

private:
    struct Held { int note = 0; uint32_t order = 0; };
    struct Sounding { int note = 0; double offPpq = 0; };

    int buildPool (const Params& p, std::array<int, kMaxPool>& pool) const
    {
        std::array<int, kMaxHeld> base {};
        for (int i = 0; i < heldCount; ++i) base[(size_t) i] = held[(size_t) i].note;
        if (p.direction != Direction::order) std::sort (base.begin(), base.begin() + heldCount);
        int n = 0;
        for (int o = 0; o < clampInt (p.octaves, 1, kMaxOctaves); ++o)
            for (int i = 0; i < heldCount; ++i)
                if (base[(size_t) i] + 12 * o <= 127) pool[(size_t) n++] = base[(size_t) i] + 12 * o;
        return n;
    }

    static int poolPosition (const Params& p, int64_t k, int n)
    {
        if (n <= 1) return 0;
        const int64_t m = n;
        switch (p.direction)
        {
            case Direction::down:   return int (m - 1 - posMod (k, m));
            case Direction::upDown:
            case Direction::downUp:
            {
                const int64_t period = 2 * m - 2, q = posMod (k, period);
                const int pos = int (q < m ? q : period - q);
                return p.direction == Direction::upDown ? pos : int (m - 1) - pos;
            }
            case Direction::random: return int (mix (uint64_t (k) ^ (uint64_t (p.seed) << 32)) % uint64_t (m));
            case Direction::up:
            case Direction::order:
            default:                return int (posMod (k, m));
        }
    }

    static int sortEvents (Event* e, int count)
    {
        for (int i = 1; i < count; ++i)   // Einfügesortierung: stabil, ohne Speicherzuteilung
        {
            const Event v = e[i];
            int j = i - 1;
            while (j >= 0 && (e[j].sample > v.sample || (e[j].sample == v.sample && e[j].on && ! v.on)))
            { e[j + 1] = e[j]; --j; }
            e[j + 1] = v;
        }
        return count;
    }

    std::array<Held, kMaxHeld> held {};
    std::array<Sounding, kMaxSounding> sounding {};
    int heldCount = 0, soundingCount = 0, lastStep = -1;
    uint32_t nextOrder = 0;
    double expectedPpq = 0;
    bool haveExpected = false;
};
} // namespace arp

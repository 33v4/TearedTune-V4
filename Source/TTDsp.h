// TearedTune V4 - core DSP. Plain C++17, no JUCE dependency (so it can be unit-tested offline).
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <initializer_list>

namespace tt
{
//==============================================================================
// Scales
constexpr int kNumScales   = 11;
constexpr int kCustomScale = 10;

inline const char* scaleName (int i)
{
    static const char* n[] = { "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Melodic Minor",
                               "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues", "Custom" };
    return n[std::max (0, std::min (kNumScales - 1, i))];
}

inline uint16_t maskOf (std::initializer_list<int> l)
{
    uint16_t m = 0;
    for (int i : l) m = (uint16_t) (m | (1u << i));
    return m;
}

// Interval mask relative to the root (bit 0 = root).
inline uint16_t scaleIntervals (int s)
{
    switch (s)
    {
        case 0:  return 0x0FFF;
        case 1:  return maskOf ({ 0, 2, 4, 5, 7, 9, 11 });
        case 2:  return maskOf ({ 0, 2, 3, 5, 7, 8, 10 });
        case 3:  return maskOf ({ 0, 2, 3, 5, 7, 8, 11 });
        case 4:  return maskOf ({ 0, 2, 3, 5, 7, 9, 11 });
        case 5:  return maskOf ({ 0, 2, 3, 5, 7, 9, 10 });
        case 6:  return maskOf ({ 0, 2, 4, 5, 7, 9, 10 });
        case 7:  return maskOf ({ 0, 2, 4, 7, 9 });
        case 8:  return maskOf ({ 0, 3, 5, 7, 10 });
        case 9:  return maskOf ({ 0, 3, 5, 6, 7, 10 });
        default: return 0x0FFF;
    }
}

// Rotates an interval mask to absolute pitch classes (bit 0 = C).
inline uint16_t absoluteMask (uint16_t intervals, int key)
{
    uint16_t m = 0;
    for (int i = 0; i < 12; ++i)
        if (intervals & (1u << i)) m = (uint16_t) (m | (1u << ((i + key) % 12)));
    return m;
}

inline float hzToMidi (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }
inline float midiToHz (float m)  { return 440.0f * std::exp2 ((m - 69.0f) / 12.0f); }

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void setLowpass (double fs, double fc, double q)
    {
        const double w = 2.0 * 3.14159265358979323846 * fc / fs;
        const double al = std::sin (w) / (2.0 * q), cw = std::cos (w), a0 = 1.0 + al;
        b0 = (1.0 - cw) * 0.5 / a0;  b1 = (1.0 - cw) / a0;  b2 = b0;
        a1 = -2.0 * cw / a0;         a2 = (1.0 - al) / a0;
    }
    void reset() { z1 = z2 = 0; }
    float process (float xf)
    {
        const double x = xf;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

//==============================================================================
// YIN pitch detector working on a decimated (~12 kHz) copy of the signal.
class PitchDetector
{
public:
    struct Result { bool voiced = false; float f0 = 0.0f; float confidence = 0.0f; };

    void prepare (double sampleRate)
    {
        sr   = sampleRate;
        dec  = std::max (1, (int) std::lround (sr / 12000.0));
        fsd  = sr / dec;
        const double fc = std::min (3000.0, 0.4 * fsd);
        lp1.setLowpass (sr, fc, 0.7071);
        lp2.setLowpass (sr, fc, 0.7071);
        W      = std::max (64, (int) (0.018 * fsd));
        tauCap = (int) std::ceil (fsd / 45.0) + 2;
        N      = W + tauCap + 1;
        hopDec = std::max (8, (int) std::lround (0.004 * fsd));
        ring.assign ((size_t) N, 0.0f);
        lin.assign ((size_t) N, 0.0f);
        d.assign ((size_t) tauCap + 3, 0.0f);
        cm.assign ((size_t) tauCap + 3, 0.0f);
        setRange (70.0f, 1000.0f);
        reset();
    }

    void reset()
    {
        lp1.reset(); lp2.reset();
        std::fill (ring.begin(), ring.end(), 0.0f);
        wpos = 0; decCount = 0; hopCount = 0;
    }

    void setRange (float minHz, float maxHz)
    {
        tauMin = std::max (2, (int) std::floor (fsd / maxHz));
        tauMax = std::min (tauCap, (int) std::ceil (fsd / minHz));
        if (tauMax <= tauMin + 2) tauMax = std::min (tauCap, tauMin + 3);
    }

    int hopSamples() const { return hopDec * dec; }

    // Feed one full-rate sample. Returns true when a new estimate is written to 'out'.
    bool push (float x, Result& out)
    {
        const float y = lp2.process (lp1.process (x));
        if (++decCount < dec) return false;
        decCount = 0;
        ring[(size_t) wpos] = y;
        wpos = (wpos + 1) % N;
        if (++hopCount < hopDec) return false;
        hopCount = 0;
        for (int i = 0; i < N; ++i) lin[(size_t) i] = ring[(size_t) ((wpos + i) % N)];
        analyse (out);
        return true;
    }

private:
    void analyse (Result& out)
    {
        out = Result();
        const float* x = lin.data();

        double e = 0.0;
        for (int j = N - W; j < N; ++j) e += (double) x[j] * x[j];
        if (std::sqrt (e / W) < 0.0015) return;           // too quiet

        const int base = N - W - tauMax;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0.0;
            const float* a = x + base;
            const float* b = x + base + tau;
            for (int j = 0; j < W; ++j) { const float df = a[j] - b[j]; s += (double) df * df; }
            d[(size_t) tau] = (float) s;
        }
        cm[0] = 1.0f;
        double run = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            run += d[(size_t) tau];
            cm[(size_t) tau] = run > 1e-12 ? (float) (d[(size_t) tau] * tau / run) : 1.0f;
        }

        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (cm[(size_t) tau] < 0.15f)
            {
                while (tau + 1 <= tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0)
        {
            float mn = 1e9f;
            for (int tau = tauMin; tau <= tauMax; ++tau)
                if (cm[(size_t) tau] < mn) { mn = cm[(size_t) tau]; best = tau; }
            if (mn > 0.35f) return;
        }

        double tauF = best;
        if (best > 1 && best < tauMax)
        {
            const double a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1];
            const double den = a - 2.0 * b + c;
            if (std::abs (den) > 1e-9) tauF += std::max (-1.0, std::min (1.0, 0.5 * (a - c) / den));
        }
        out.f0 = (float) (fsd / tauF);
        out.confidence = 1.0f - cm[(size_t) best];
        out.voiced = true;
    }

    double sr = 44100, fsd = 11025;
    int dec = 4, W = 360, tauCap = 270, N = 640, hopDec = 60, tauMin = 12, tauMax = 170;
    int wpos = 0, decCount = 0, hopCount = 0;
    Biquad lp1, lp2;
    std::vector<float> ring, lin, d, cm;
};

//==============================================================================
// Pitch-synchronous two-tap delay-line shifter. Grain length is a whole number of
// detected periods so the two crossfaded taps stay in phase (less warble/comb).
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1; while (size < (int) (0.25 * sr)) size <<= 1;
        mask = size - 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        wpos = 0;
        Lmin = 0.016 * sr; Lmax = 0.060 * sr; extra = 0.016 * sr;
        Ltarget = 0.020 * sr;
        p[0] = 0.0; p[1] = 0.5; L[0] = L[1] = Ltarget;
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        p[0] = 0.0; p[1] = 0.5; L[0] = L[1] = Ltarget;
    }
    double minGrain() const { return Lmin; }
    double maxGrain() const { return Lmax; }
    void setGrainTarget (double samples) { Ltarget = std::max (Lmin, std::min (Lmax, samples)); }

    void process (float in0, float in1, double ratio, float& out0, float& out1)
    {
        buf[0][(size_t) wpos] = in0;
        buf[1][(size_t) wpos] = in1;

        double w[2]; float s[2][2];
        for (int t = 0; t < 2; ++t)
        {
            const double d = 2.0 + extra + p[t] * L[t];
            const double rp = (double) wpos - d;
            const double fl = std::floor (rp);
            const int i1 = (int) fl; const float fr = (float) (rp - fl);
            for (int c = 0; c < 2; ++c) s[t][c] = cubic (buf[c], i1, fr);
            const double sn = std::sin (3.14159265358979323846 * p[t]);
            w[t] = sn * sn;
        }
        double ws = w[0] + w[1];
        if (ws < 1e-6) { w[0] = 1.0; w[1] = 0.0; ws = 1.0; }
        out0 = (float) ((w[0] * s[0][0] + w[1] * s[1][0]) / ws);
        out1 = (float) ((w[0] * s[0][1] + w[1] * s[1][1]) / ws);

        for (int t = 0; t < 2; ++t)
        {
            p[t] += (1.0 - ratio) / L[t];
            if (p[t] >= 1.0 || p[t] < 0.0)
            {
                p[t] -= std::floor (p[t]);
                L[t] = Ltarget;
            }
        }
        wpos = (wpos + 1) & mask;
    }

private:
    float cubic (const std::vector<float>& b, int i1, float f) const
    {
        const float y0 = b[(size_t) ((i1 - 1) & mask)], y1 = b[(size_t) (i1 & mask)],
                    y2 = b[(size_t) ((i1 + 1) & mask)], y3 = b[(size_t) ((i1 + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    double sr = 44100, Lmin = 705, Lmax = 2646, extra = 705, Ltarget = 882, p[2] = { 0.0, 0.5 }, L[2] = { 1058, 1058 };
    std::vector<float> buf[2];
    int size = 16384, mask = 16383, wpos = 0;
};

//==============================================================================
struct Params
{
    uint16_t mask = 0x0FFF;     // allowed pitch classes (bit0 = C)
    float retuneMs = 20.0f;     // 0 = instant ("hard tune")
    float humanize = 0.0f;      // 0..1
    float amount = 1.0f;        // 0..1 correction strength
    float transpose = 0.0f;     // semitones
    float detune = 0.0f;        // cents
    float minHz = 70.0f, maxHz = 1000.0f;
    float mix = 1.0f;           // 0..1 wet
    float outGainDb = 0.0f;
};

class AutoTuneEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        det.prepare (sr);
        shifter.prepare (sr);
        latency = (int) std::lround (0.027 * sr);
        dryLen = 1; while (dryLen < (int) (0.1 * sr)) dryLen <<= 1;
        for (auto& b : dry) b.assign ((size_t) dryLen, 0.0f);
        ratioCoef = 1.0 - std::exp (-1.0 / (0.003 * sr));
        hopSec = det.hopSamples() / sr;
        reset();
    }

    void reset()
    {
        det.reset(); shifter.reset();
        for (auto& b : dry) std::fill (b.begin(), b.end(), 0.0f);
        dpos = 0; ratio = ratioTarget = 1.0; corr = 0.0; curTarget = -1; hold = 0.0; unvoicedT = 1.0;
        haveHist = false; meterIn = meterOut = -1.0f; meterTarget = -1; meterShift = 0.0f;
        hz = 0.0f;
    }

    void setParams (const Params& np)
    {
        P = np;
        det.setRange (P.minHz, P.maxHz);
        gain = std::pow (10.0f, P.outGainDb / 20.0f);
    }

    int   getLatencySamples() const { return latency; }
    float getInputMidi()  const { return meterIn; }      // <0 when unvoiced
    float getOutputMidi() const { return meterOut; }
    int   getTargetNote() const { return meterTarget; }  // absolute MIDI note or -1
    float getShiftCents() const { return meterShift; }

    // In-place. r may be nullptr for mono.
    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float in0 = l[i];
            const float in1 = r ? r[i] : in0;
            const float mono = r ? 0.5f * (in0 + in1) : in0;

            PitchDetector::Result res;
            if (det.push (mono, res)) control (res);

            ratio += (ratioTarget - ratio) * ratioCoef;
            float w0, w1;
            shifter.process (in0, in1, ratio, w0, w1);

            dry[0][(size_t) dpos] = in0; dry[1][(size_t) dpos] = in1;
            const int rp = (dpos - latency) & (dryLen - 1);
            const float d0 = dry[0][(size_t) rp], d1 = dry[1][(size_t) rp];
            dpos = (dpos + 1) & (dryLen - 1);

            l[i] = (w0 * P.mix + d0 * (1.0f - P.mix)) * gain;
            if (r) r[i] = (w1 * P.mix + d1 * (1.0f - P.mix)) * gain;
        }
    }

private:
    int nearestAllowed (float midi)
    {
        if (P.mask == 0) return -1;
        const int base = (int) std::floor (midi);
        int best = -1; float bd = 1e9f;
        for (int n = base - 7; n <= base + 8; ++n)
        {
            if (!(P.mask & (1u << (((n % 12) + 12) % 12)))) continue;
            const float dd = std::abs ((float) n - midi);
            if (dd < bd) { bd = dd; best = n; }
        }
        if (curTarget >= 0 && (P.mask & (1u << (curTarget % 12))) && std::abs ((float) curTarget - midi) <= bd + 0.15f)
            return curTarget;
        return best;
    }

    void control (const PitchDetector::Result& res)
    {
        float shiftC = corr;
        if (res.voiced)
        {
            const float raw = hzToMidi (res.f0);
            if (!haveHist) { hist[0] = hist[1] = hist[2] = raw; haveHist = true; }
            else { hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = raw; }
            const float a = hist[0], b = hist[1], c = hist[2];
            const float midi = std::max (std::min (a, b), std::min (std::max (a, b), c));   // median of 3
            unvoicedT = 0.0;

            const bool noNotes = (P.mask == 0);                 // every note switched off: leave the pitch alone
            const int target = noNotes ? -1 : nearestAllowed (midi);
            if (target != curTarget) { curTarget = target; hold = 0.0; } else hold += hopSec;

            const float err = noNotes ? 0.0f : ((float) target - midi) * 100.0f;
            const double ht = std::min (1.0, hold / 0.25);
            const double sm = ht * ht * (3.0 - 2.0 * ht);
            const double tau = P.retuneMs * 0.001 + (double) P.humanize * 0.15 * sm;
            const double al = tau <= 1e-4 ? 1.0 : 1.0 - std::exp (-hopSec / tau);
            corr += (err - corr) * (float) al;

            hz = midiToHz (midi);
            const double T = sr / hz;
            const double m = std::max (1.0, std::ceil (shifter.minGrain() / (2.0 * T)));
            shifter.setGrainTarget (2.0 * m * T);

            meterIn = midi; meterTarget = target;
            shiftC = corr * P.amount + P.transpose * 100.0f + P.detune;
            meterOut = midi + shiftC * 0.01f;
        }
        else
        {
            unvoicedT += hopSec;
            haveHist = false;
            if (unvoicedT > 0.06) corr *= (float) std::exp (-hopSec / 0.05);
            curTarget = (unvoicedT > 0.3) ? -1 : curTarget;
            shiftC = corr * P.amount + P.transpose * 100.0f + P.detune;
            meterIn = -1.0f; meterOut = -1.0f; if (unvoicedT > 0.3) meterTarget = -1;
        }
        meterShift = shiftC;
        ratioTarget = std::exp2 ((double) shiftC / 1200.0);
    }

    double sr = 44100, ratio = 1.0, ratioTarget = 1.0, ratioCoef = 0.01, hopSec = 0.004, hold = 0.0, unvoicedT = 1.0;
    PitchDetector det; PitchShifter shifter; Params P;
    float corr = 0.0f, gain = 1.0f, hz = 0.0f, hist[3] = { 0, 0, 0 };
    bool haveHist = false;
    int curTarget = -1, latency = 512, dryLen = 8192, dpos = 0;
    std::vector<float> dry[2];
    float meterIn = -1.0f, meterOut = -1.0f, meterShift = 0.0f; int meterTarget = -1;
};

} // namespace tt

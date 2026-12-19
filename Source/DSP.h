// VoiceTune DSP core: pure C++17, no JUCE dependency (so it can be unit tested).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace vt
{

// ---------------------------------------------------------------- delay line
class DelayLine
{
public:
    void prepare (int numSamples)
    {
        len = numSamples;
        buf.assign ((size_t) std::max (numSamples, 1), 0.0f);
        idx = 0;
    }
    float process (float x)
    {
        if (len <= 0) return x;
        float y = buf[(size_t) idx];
        buf[(size_t) idx] = x;
        if (++idx >= len) idx = 0;
        return y;
    }
private:
    std::vector<float> buf;
    int len = 0, idx = 0;
};

// -------------------------------------------------------------- pitch shifter
// Two-tap crossfaded delay-line shifter (ratio > 1 raises pitch).
// The spacing between the two taps is locked to a whole number of detected
// pitch periods, so the taps stay in phase and don't cancel while crossfading.
// Nominal latency = nominalOffset samples (~20 ms).
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        nominal = std::max (128, (int) std::lround (sampleRate * 0.020));
        minOff  = std::max (64,  (int) std::lround (sampleRate * 0.008));
        maxOff  = std::max (nominal, (int) std::lround (sampleRate * 0.030));
        int size = 1;
        while (size < maxOff * 2 + 8) size <<= 1;
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        w = 0;
        d0 = 0.0f;
        offset = target = (float) nominal;
    }
    int latency() const { return nominal; }

    // periodSamples: detected input period in samples (<= 0 if unknown)
    float process (float in, float ratio, float periodSamples)
    {
        buf[(size_t) w] = in;

        if (periodSamples > 20.0f)
        {
            const float k = std::max (1.0f, std::round ((float) nominal / periodSamples));
            target = std::clamp (k * periodSamples, (float) minOff, (float) maxOff);
        }
        const float oldG = 2.0f * offset;
        offset += 0.0005f * (target - offset);
        const float g = 2.0f * offset;
        d0 *= g / oldG;                       // keep crossfade phase when spacing changes

        float d1 = d0 + offset;
        if (d1 >= g) d1 -= g;

        const float win0 = 0.5f - 0.5f * std::cos (6.2831853f * d0 / g);
        const float win1 = 1.0f - win0;
        const float out = win0 * readAt (d0) + win1 * readAt (d1);

        d0 += 1.0f - ratio;
        if (d0 >= g) d0 -= g;
        else if (d0 < 0.0f) d0 += g;

        w = (w + 1) & mask;
        return out;
    }

private:
    float readAt (float d) const
    {
        float rp = (float) w - d;
        if (rp < 0.0f) rp += (float) (mask + 1);
        const int i0 = (int) rp;
        const float fr = rp - (float) i0;
        return buf[(size_t) (i0 & mask)] * (1.0f - fr) + buf[(size_t) ((i0 + 1) & mask)] * fr;
    }

    std::vector<float> buf;
    int nominal = 960, minOff = 384, maxOff = 1440, mask = 4095, w = 0;
    float d0 = 0.0f, offset = 960.0f, target = 960.0f;
};

// -------------------------------------------------------------- pitch detector
// YIN on a ~12 kHz decimated copy of the signal. Returns 0 Hz when unvoiced.
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        decim = std::max (1, (int) std::lround (sampleRate / 12000.0));
        dsr = sampleRate / decim;
        maxLag = (int) (dsr / 60.0);            // lowest pitch ~60 Hz
        minLag = std::max (2, (int) (dsr / 1000.0)); // highest ~1 kHz
        frame = win + maxLag + 2;
        ring.assign ((size_t) frame, 0.0f);
        tmp.assign ((size_t) frame, 0.0f);
        d.assign ((size_t) maxLag + 2, 0.0f);
        cm.assign ((size_t) maxLag + 2, 0.0f);
        hopSec = (float) (hopDec * decim / sampleRate);
        pos = acc = 0; accN = sinceDetect = filled = 0;
        hz = 0.0f;
    }
    float hopSeconds() const { return hopSec; }
    float pitch() const { return hz; }

    // feed one input sample; returns true when a new estimate is available
    bool push (float x)
    {
        acc += x;
        if (++accN < decim) return false;
        const float v = acc / (float) decim;
        acc = 0.0f; accN = 0;

        ring[(size_t) pos] = v;
        pos = (pos + 1) % frame;
        if (filled < frame) { ++filled; return false; }
        if (++sinceDetect < hopDec) return false;
        sinceDetect = 0;
        detect();
        return true;
    }

private:
    void detect()
    {
        double energy = 0.0;
        for (int i = 0; i < frame; ++i)
        {
            const float s = ring[(size_t) ((pos + i) % frame)];
            tmp[(size_t) i] = s;
            energy += (double) s * s;
        }
        if (std::sqrt (energy / frame) < 0.004) { hz = 0.0f; return; }   // gate

        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < win; ++j)
            {
                const float diff = tmp[(size_t) j] - tmp[(size_t) (j + tau)];
                sum += diff * diff;
            }
            d[(size_t) tau] = sum;
        }
        float running = 0.0f;
        cm[0] = 1.0f;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            running += d[(size_t) tau];
            cm[(size_t) tau] = running > 0.0f ? d[(size_t) tau] * (float) tau / running : 1.0f;
        }

        int best = -1;
        for (int tau = minLag; tau < maxLag; ++tau)
        {
            if (cm[(size_t) tau] < threshold)
            {
                while (tau + 1 < maxLag && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0) { hz = 0.0f; return; }

        float tauF = (float) best;
        if (best > 1 && best < maxLag)
        {
            const float s0 = cm[(size_t) best - 1], s1 = cm[(size_t) best], s2 = cm[(size_t) best + 1];
            const float den = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::fabs (den) > 1e-9f) tauF += (s2 - s0) / den;
        }
        hz = (float) (dsr / tauF);
    }

    static constexpr int win = 512, hopDec = 128;
    static constexpr float threshold = 0.15f;
    std::vector<float> ring, tmp, d, cm;
    int decim = 4, maxLag = 200, minLag = 12, frame = 0, pos = 0, accN = 0, sinceDetect = 0, filled = 0;
    double dsr = 12000.0;
    float acc = 0.0f, hz = 0.0f, hopSec = 0.01f;
};

// ------------------------------------------------------------------------ tuner
class Tuner
{
public:
    void reset() { corr = 0.0f; target = 0.0f; unvoiced = 0.0f; }

    // returns smoothed correction in semitones
    float update (float hz, float userShift, int key, int scale,
                  float speedMs, float amount, float hopSec)
    {
        if (hz > 0.0f)
        {
            unvoiced = 0.0f;
            const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f) + userShift;
            target = amount * (nearestNote (midi, key, scale) - midi);
        }
        else
        {
            unvoiced += hopSec;
            if (unvoiced > 0.12f) target = 0.0f;   // hold briefly through dropouts
        }
        const float tau = speedMs * 0.001f;
        const float a = tau <= 0.0005f ? 1.0f : 1.0f - std::exp (-hopSec / tau);
        corr += a * (target - corr);
        return corr;
    }

private:
    static bool allowed (int n, int key, int scale)
    {
        static const int masks[3] = {
            0xFFF,                                                   // chromatic
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11), // major
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10)  // minor
        };
        const int pc = (((n - key) % 12) + 12) % 12;
        return (masks[std::clamp (scale, 0, 2)] >> pc) & 1;
    }
    static float nearestNote (float midi, int key, int scale)
    {
        const int c = (int) std::lround (midi);
        float best = (float) c, bd = 1e9f;
        for (int n = c - 6; n <= c + 6; ++n)
            if (allowed (n, key, scale))
            {
                const float dist = std::fabs ((float) n - midi);
                if (dist < bd) { bd = dist; best = (float) n; }
            }
        return best;
    }
    float corr = 0.0f, target = 0.0f, unvoiced = 0.0f;
};

// ------------------------------------------------------------------------- core
struct Params
{
    float shiftSt = 0.0f;   // voice changer: pitch shift in semitones
    int   key = 0;          // 0 = C ... 11 = B
    int   scale = 0;        // 0 chromatic, 1 major, 2 minor
    float speedMs = 30.0f;  // retune speed (0 = hard "T-Pain" snap)
    float amount = 1.0f;    // 0..1 correction strength
    float robot = 0.0f;     // 0..1 ring-mod amount
    float robotHz = 80.0f;
    float mix = 1.0f;       // dry/wet
};

class Core
{
public:
    static constexpr int maxCh = 2;

    void prepare (double sampleRate, int channels)
    {
        sr = sampleRate;
        nCh = std::min (channels, maxCh);
        detector.prepare (sampleRate);
        for (int c = 0; c < maxCh; ++c)
        {
            shifter[c].prepare (sampleRate);
            dry[c].prepare (shifter[c].latency());
        }
        tuner.reset();
        smShift = corr = 0.0f; phase = 0.0f;
    }
    int latency() const { return shifter[0].latency(); }

    void process (float* const* data, int numCh, int n, const Params& p)
    {
        numCh = std::min (numCh, nCh);
        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) mono += data[c][i];
            mono /= (float) std::max (numCh, 1);

            if (detector.push (mono))
                corr = tuner.update (detector.pitch(), smShift, p.key, p.scale,
                                     p.speedMs, p.amount, detector.hopSeconds());

            const float hzIn = detector.pitch();
            const float period = hzIn > 0.0f ? (float) sr / hzIn : 0.0f;
            smShift += 0.002f * (p.shiftSt - smShift);
            const float ratio = std::clamp (std::exp2 ((smShift + corr) / 12.0f), 0.25f, 4.0f);

            phase += p.robotHz / (float) sr;
            if (phase >= 1.0f) phase -= 1.0f;
            const float carrier = std::sin (6.2831853f * phase);

            for (int c = 0; c < numCh; ++c)
            {
                const float in = data[c][i];
                const float d = dry[c].process (in);
                float wet = shifter[c].process (in, ratio, period);
                wet *= (1.0f - p.robot) + p.robot * carrier;
                data[c][i] = d + p.mix * (wet - d);
            }
        }
    }

private:
    double sr = 48000.0;
    int nCh = 2;
    PitchDetector detector;
    Tuner tuner;
    PitchShifter shifter[maxCh];
    DelayLine dry[maxCh];
    float smShift = 0.0f, corr = 0.0f, phase = 0.0f;
};

} // namespace vt

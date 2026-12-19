#include "../Source/DSP.h"
#include <cstdio>
#include <cmath>
#include <vector>

static float measure (const std::vector<float>& x, double sr)
{
    vt::PitchDetector det; det.prepare (sr);
    float last = 0.f; int voiced = 0; double sum = 0;
    for (size_t i = 0; i < x.size(); ++i)
        if (det.push (x[i]) && i > x.size() / 2 && det.pitch() > 0) { sum += det.pitch(); ++voiced; }
    (void) last;
    return voiced ? (float) (sum / voiced) : 0.f;
}

int main()
{
    const double sr = 48000.0;
    int fails = 0;
    auto check = [&] (const char* name, float got, float want, float tolHz)
    {
        bool ok = std::fabs (got - want) <= tolHz;
        std::printf ("%-34s got %8.2f Hz  want %8.2f Hz  %s\n", name, got, want, ok ? "PASS" : "FAIL");
        if (! ok) ++fails;
    };

    auto go = [&] (float freq, vt::Params p)
    {
        const int n = (int) (sr * 3);
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            double t = 2.0 * M_PI * freq * i / sr;
            x[(size_t) i] = (float) (0.3 * std::sin (t) + 0.15 * std::sin (2 * t) + 0.08 * std::sin (3 * t));
        }
        vt::Core core; core.prepare (sr, 1);
        for (int i = 0; i < n; i += 256)
        {
            float* ch[1] = { x.data() + i };
            core.process (ch, 1, std::min (256, n - i), p);
        }
        return measure (x, sr);
    };

    vt::Params p;
    p.speedMs = 0; p.amount = 1;               // hard snap, chromatic
    check ("snap 230 Hz -> A#3", go (230.f, p), 233.08f, 2.0f);
    check ("snap 215 Hz -> A3", go (215.f, p), 220.00f, 2.0f);

    vt::Params q; q.amount = 0; q.shiftSt = 12.f;
    check ("shift +12 st: 220 -> 440", go (220.f, q), 440.0f, 5.0f);
    q.shiftSt = -12.f;
    check ("shift -12 st: 440 -> 220", go (440.f, q), 220.0f, 3.0f);

    vt::Params m; m.speedMs = 0; m.scale = 1; m.key = 0;  // C major
    check ("C major: 226 Hz (A#-ish) -> A3", go (226.f, m), 220.0f, 2.0f);

    vt::Params off; off.amount = 0; off.shiftSt = 0;
    check ("bypass-ish: 230 stays 230", go (230.f, off), 230.0f, 1.5f);

    std::printf (fails ? "\n%d test(s) FAILED\n" : "\nAll tests passed\n", fails);
    return fails ? 1 : 0;
}

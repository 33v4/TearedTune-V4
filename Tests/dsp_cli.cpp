// Offline test driver: reads mono float32 raw from stdin, writes processed float32 raw to stdout.
// Usage: dsp_cli <sr> <maskHex> <retuneMs> <humanize> <amount> <transposeSemis> <detuneCents> <mix> [stereo]
#include "../Source/TTDsp.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
int main (int argc, char** argv)
{
    if (argc < 9) { std::fprintf (stderr, "args\n"); return 1; }
    const double sr = std::atof (argv[1]);
    tt::Params p;
    p.mask = (uint16_t) std::strtol (argv[2], nullptr, 16);
    p.retuneMs = (float) std::atof (argv[3]); p.humanize = (float) std::atof (argv[4]);
    p.amount = (float) std::atof (argv[5]);   p.transpose = (float) std::atof (argv[6]);
    p.detune = (float) std::atof (argv[7]);   p.mix = (float) std::atof (argv[8]);
    const bool stereo = argc > 9;
    std::vector<float> in;
    float buf[4096]; size_t n;
    while ((n = std::fread (buf, sizeof (float), 4096, stdin)) > 0) in.insert (in.end(), buf, buf + n);
    tt::AutoTuneEngine e; e.prepare (sr); e.setParams (p);
    std::vector<float> r = in;
    const size_t B = 512;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); i += B)
    {
        const int m = (int) std::min (B, in.size() - i);
        e.process (in.data() + i, stereo ? r.data() + i : nullptr, m);
    }
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::fprintf (stderr, "latency=%d samples, cpu: %.2f%% of realtime\n", e.getLatencySamples(), 100.0 * secs / (in.size() / sr));
    std::fwrite (in.data(), sizeof (float), in.size(), stdout);
    return 0;
}

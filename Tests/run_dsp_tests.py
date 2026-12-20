#!/usr/bin/env python3
"""Offline DSP tests for TearedTune. Build the CLI first:
   g++ -O2 -std=c++17 -o dsp_cli dsp_cli.cpp      then:  python3 run_dsp_tests.py ./dsp_cli
The f0 measurement here is independent of the plugin's own detector (FFT autocorrelation + parabolic peak)."""
import subprocess, sys, numpy as np

CLI = sys.argv[1] if len(sys.argv) > 1 else "./dsp_cli"
CMAJ = 0b101010110101   # C D E F G A B  (bit0 = C)
CHROM = 0xFFF
results = []

def run(x, sr, mask=CMAJ, speed=0, hum=0, amt=1, tr=0, det=0, mix=1, stereo=False):
    args = [CLI, str(sr), "%x" % mask, str(speed), str(hum), str(amt), str(tr), str(det), str(mix)]
    out = subprocess.run(args, input=x.astype("<f4").tobytes(), capture_output=True)
    info = out.stderr.decode().strip()
    return np.frombuffer(out.stdout, dtype="<f4").astype(np.float64), info

def voice(f0_curve, sr, breath=0.003, seed=1):
    """Vowel-like additive voice following an f0 curve (Hz per sample)."""
    rng = np.random.default_rng(seed)
    ph = np.cumsum(2 * np.pi * f0_curve / sr)
    y = np.zeros_like(f0_curve)
    for h in range(1, 40):
        fh = h * f0_curve
        a = (1.0 / h ** 1.1) * (1 + 4 * np.exp(-((fh - 700) / 250) ** 2) + 2.5 * np.exp(-((fh - 1250) / 300) ** 2))
        a = np.where(fh < 0.45 * sr, a, 0)
        y += a * np.sin(h * ph + 0.3 * h)
    y /= np.max(np.abs(y)); y *= 0.5
    return y + breath * rng.standard_normal(len(y))

def f0_est(x, sr, lo=60, hi=1100):
    n = len(x); x = x - x.mean()
    X = np.fft.rfft(x, 2 * n); ac = np.fft.irfft(np.abs(X) ** 2)[:n]
    ac /= (ac[0] + 1e-12)
    a, b = int(sr / hi), int(sr / lo)
    seg = ac[a:b]; k = np.argmax(seg) + a
    if 1 < k < len(ac) - 1:
        y0, y1, y2 = ac[k - 1], ac[k], ac[k + 1]
        d = y0 - 2 * y1 + y2
        k = k + (0.5 * (y0 - y2) / d if abs(d) > 1e-12 else 0)
    return sr / k, ac[int(round(k))]

def cents(a, b): return 1200 * np.log2(a / b)
def nearest_note_hz(f, mask):
    m = 69 + 12 * np.log2(f / 440)
    cands = [n for n in range(int(m) - 8, int(m) + 9) if mask & (1 << (n % 12))]
    n = min(cands, key=lambda n: abs(n - m))
    return 440 * 2 ** ((n - 69) / 12)

def check(name, ok, detail=""):
    results.append(ok); print(("PASS  " if ok else "FAIL  ") + name + ("   " + detail if detail else ""))

for sr in (44100, 48000, 96000):
    print(f"\n=== sample rate {sr} ===")
    # 1. steady detuned tones, hard tune
    errs_in, errs_out = [], []
    for f in (110.0, 146.0, 196.0 * 1.02, 225.0, 261.0 * 1.02, 305.0, 392.0 * 0.98, 455.0, 587.0 * 1.015, 783.0):
        x = voice(np.full(int(1.5 * sr), f), sr)
        y, _ = run(x, sr)
        w = slice(int(1.0 * sr), int(1.0 * sr) + 4096)
        fo, conf = f0_est(y[w], sr); tgt = nearest_note_hz(f, CMAJ)
        errs_in.append(abs(cents(f, tgt))); errs_out.append(abs(cents(fo, tgt)))
    check("hard-tune lands on scale note (|err| < 6 cents, all tones)", max(errs_out) < 6,
          f"input err max {max(errs_in):.1f}c -> output err max {max(errs_out):.1f}c, mean {np.mean(errs_out):.1f}c")

# 2. vibrato flattening vs preservation
sr = 48000; t = np.arange(int(3 * sr)) / sr
f = 261.63 * 2 ** ((35 * np.sin(2 * np.pi * 5.5 * t) + 10) / 1200)
x = voice(f, sr)
def track(y, win=2048, hop=1024):
    out = []
    for i in range(int(0.6 * sr), len(y) - win, hop): out.append(f0_est(y[i:i + win], sr)[0])
    return np.array(out)
tin = track(x)
for sp, expect in ((0, "flat"), (400, "kept")):
    y, _ = run(x, sr, speed=sp); to = track(y)
    sd_in = np.std(1200 * np.log2(tin)); sd_out = np.std(1200 * np.log2(to))
    if expect == "flat": check("speed 0 ms flattens vibrato", sd_out < 0.25 * sd_in, f"pitch std {sd_in:.1f}c -> {sd_out:.1f}c")
    else: check("speed 400 ms keeps most of the vibrato", sd_out > 0.5 * sd_in, f"pitch std {sd_in:.1f}c -> {sd_out:.1f}c")

# 3. amount = 0 leaves pitch alone; transpose +12 doubles it; detune works
x = voice(np.full(int(1.5 * sr), 230.0), sr); w = slice(int(1.0 * sr), int(1.0 * sr) + 4096)
y, _ = run(x, sr, amt=0); fo, _ = f0_est(y[w], sr); check("amount 0 % keeps original pitch", abs(cents(fo, 230)) < 4, f"{cents(fo,230):+.1f}c")
y, _ = run(x, sr, mask=0); fo, _ = f0_est(y[w], sr); check("no notes enabled -> pitch untouched", abs(cents(fo, 230)) < 4, f"{cents(fo,230):+.1f}c")
y, _ = run(x, sr, amt=0, tr=12); fo, _ = f0_est(y[w], sr, hi=1100); check("transpose +12 st doubles pitch", abs(cents(fo, 460)) < 8, f"{cents(fo,460):+.1f}c")
y, _ = run(x, sr, amt=0, tr=-5); fo, _ = f0_est(y[w], sr); check("transpose -5 st", abs(cents(fo, 230 * 2 ** (-5 / 12))) < 8, f"{cents(fo,230*2**(-5/12)):+.1f}c")
y, _ = run(x, sr, amt=0, det=50); fo, _ = f0_est(y[w], sr); check("detune +50c", abs(cents(fo, 230 * 2 ** (50 / 1200))) < 6, f"{cents(fo,230*2**(50/1200)):+.1f}c")

# 4. dry path: mix 0 is a pure delay of the input (latency)
y, info = run(x, sr, mix=0); lat = int(info.split("latency=")[1].split()[0])
check("mix 0 % = exact delayed dry signal", np.max(np.abs(y[lat:] - x[:len(x) - lat])) < 1e-6, f"reported latency {lat} samples = {1000*lat/sr:.1f} ms")
print("      ", info)

# 5. unvoiced noise passes at similar level, silence stays silent, no NaN/Inf
rng = np.random.default_rng(3); nz = 0.1 * rng.standard_normal(sr)
y, _ = run(nz, sr); r = np.sqrt(np.mean(y[4000:] ** 2)) / np.sqrt(np.mean(nz ** 2))
check("noise (unvoiced) level preserved (0.8-1.2x)", 0.8 < r < 1.2, f"gain {r:.2f}x")
y, _ = run(np.zeros(sr), sr); check("silence -> silence", np.max(np.abs(y)) == 0)
y, _ = run(np.clip(5 * rng.standard_normal(sr), -1, 1), sr, speed=0, tr=12); check("extreme input: no NaN/Inf", np.all(np.isfinite(y)))

# 6. glide + discontinuity check (click detector): sung slide C4->E4 through hard tune
t = np.arange(int(2 * sr)) / sr
f = 261.63 * 2 ** (np.clip((t - 0.5) / 0.8, 0, 1) * 4 / 12); x = voice(f, sr)
y, _ = run(x, sr, speed=0)
d = np.abs(np.diff(y)); ref = np.abs(np.diff(x)).max()
check("no clicks on a note change (max sample jump < 1.6x input's)", d[2000:].max() < 1.6 * ref, f"{d[2000:].max():.3f} vs {ref:.3f}")
tr = [f0_est(y[i:i + 2048], sr)[0] for i in range(int(1.6 * sr), int(1.9 * sr), 1024)]
check("slide ends on E4", abs(cents(np.median(tr), 329.63)) < 8, f"{cents(np.median(tr),329.63):+.1f}c")

# 7. output periodicity (sound quality proxy): normalised autocorr peak
x = voice(np.full(int(1.5 * sr), 225.0), sr); y, _ = run(x, sr); w = slice(int(1.0 * sr), int(1.0 * sr) + 4096)
_, c_in = f0_est(x[w], sr); _, c_out = f0_est(y[w], sr)
check("output stays periodic (autocorr peak > 0.9)", c_out > 0.9, f"input {c_in:.3f}, output {c_out:.3f}")

print(f"\n{sum(results)}/{len(results)} checks passed")
sys.exit(0 if all(results) else 1)

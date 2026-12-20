# TearedTune V4

Auto-tune VST3 for FL Studio (Windows, 64-bit). Real-time pitch correction with a scale-aware
pitch graph, clickable note keyboard, retune speed / humanize, transpose, detune, mix and output.

![preview](docs/preview.png)

## Get the plugin (no installs needed on your PC)

1. Go to github.com and create a **new private repository** (any name).
2. In the new repo click **Add file > Upload files**, then drag in **everything from this folder**:
   `CMakeLists.txt`, `Source`, `Tests`, `docs`, `.gitignore` **and the `.github` folder**. Click **Commit changes**.
   - If your browser skips the `.github` folder, use **Add file > Create new file**, type
     `.github/workflows/build.yml` as the name, paste in the contents of that file, and commit.
3. Open the repo's **Actions** tab. The build "Build TearedTune V4 (Windows VST3)" starts by itself
   (or click it, then **Run workflow**). It takes about 5-10 minutes. Wait for the green check.
4. Click the finished run, scroll to **Artifacts**, and download **TearedTune-V4-VST3** (a zip).
5. Unzip it. Copy the folder **`TearedTune V4.vst3`** into `C:\Program Files\Common Files\VST3`
   (Windows will ask for admin permission).
6. In FL Studio: **Options > Manage plugins > Find installed plugins** (rescan). Then add
   **TearedTune V4** from the plugin database as an effect on a mixer track.

If the build fails (red X), open the failed step, copy the error text, and send it back to me.

## How to use it

- Set **Key** and **Scale** to your song. Notes outside the scale are never targeted.
- **Retune Speed**: 0-10 ms = hard, robotic "T-Pain" snap. 30-100 ms = natural. 200+ ms = gentle.
- **Humanize**: lets long notes relax so sustained notes sound less rigid.
- **Amount**: how much correction is applied. **Mix**: wet/dry (keep 100% for the cleanest sound).
- **Voice Range**: pick Low/High if the pitch detector jumps octaves on your voice.
- Click keys on the keyboard to build your own scale (switches Scale to "Custom").
- **MIDI**: when on, held MIDI notes become the only allowed notes (see untested list below).
- Double-click any knob to reset it.
- The plugin reports about 27 ms of latency; FL Studio compensates automatically.

## What was tested, and what was NOT

Tested here (Linux, same JUCE 8.0.9):
- The DSP, offline, with an independent pitch measurement. 17/17 checks pass: hard-tune lands on
  scale notes within ~4 cents at 44.1/48/96 kHz, vibrato is flattened at 0 ms and kept at 400 ms,
  transpose/detune/amount/mix behave correctly, no clicks on note changes, silence/noise/extreme
  input are safe, CPU use is under 1% of one core. (`Tests/`, optional to run.)
- The full plugin compiles as a VST3 and passes the **pluginval** validator at strictness 8
  (parameters, state save/restore, buffer sizes, editor open/close).
- The preview image is a real render of the plugin's own UI code, fed by the real DSP.

NOT tested:
- **The Windows/Visual Studio build.** I could only compile on Linux. A Windows-only compile error is possible.
- **FL Studio itself.** Not loaded in FL, not scanned, not auditioned by ear.
- **Real vocals.** Only synthetic voices. Noisy, breathy, very low or very high voices, or recordings with
  heavy reverb/backing noise, may cause detection glitches. Use Voice Range to help.
- **How it sounds** compared with Auto-Tune or Waves Tune. Retune quality should be decent (it is a
  pitch-synchronous shifter), but there is no formant preservation, so big transposes (more than a few
  semitones) will sound chipmunk-like or robotic.
- **MIDI input in FL Studio for an effect plugin.** It is enabled but unverified.
- Mix below 100% can sound slightly phasey, because the wet path's delay varies a little with pitch.
- Windows fonts differ slightly from the Linux preview (Segoe UI is used on Windows).
- Windows SmartScreen or antivirus may warn about an unsigned plugin; that is expected.

## Notes

- This is an original plugin. The Blitztune archive you sent contained only compiled binaries
  (no source code or artwork), so there was nothing to reskin; TearedTune is built from scratch with its own look.
- Built with JUCE 8 (fetched automatically by CMake). JUCE is dual-licensed (AGPLv3 / commercial);
  check its license if you plan to sell or publicly distribute the plugin.

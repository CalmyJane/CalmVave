# CalmVave: a hidden synth mode for the M-VAVE FM-1

CalmVave is a fork of M-VAVE's official open firmware, [m-vave/fm1_open](https://github.com/m-vave/fm1_open) (FM1 Open V14).
By default the FM-1 behaves exactly like the stock FM1 Open firmware. A secret gesture switches the whole
instrument into **Calmy Jane mode**. The mode greets you with a spoken "Hello Calmy Jane!" sample and a short
acid riff, then opens a synth menu with four new engines and a groovebox-style step sequencer.

> **Enter or leave:** hold **OCT-** and **OCT+** together for one second.

The original upstream README is kept as [README.upstream.md](README.upstream.md).

## Synths

Every synth uses the stock control scheme: **EDIT** cycles the tone pages, **ENV** opens the envelope,
**KNOB 1-4** edit the four parameters shown at the bottom, and the top encoder flips pages. The **LFO**
button opens a modulation section that works differently on each synth.

| # | Synth | Character | EDIT pages | ENV | LFO button becomes |
|---|-------|-----------|------------|-----|--------------------|
| 1 | **ACID** | Mono 303-style bass with a 24 dB zero-delay ladder filter, accent buildup, slide, and four drive types | FILTER (cutoff, reso, env mod, decay) · VOICE (wave, tune, slide, accent) · DIRT (drive, type, sub, level) | amp decay, release, accent decay, key tracking | **WOBBLE**: tempo-synced LFO (4 bars to 1/32) aimed at cutoff, resonance, pitch or volume |
| 2 | **NEON** | Supersaw cloud with 4 voices × 5 detuned saws in stereo, a sub oscillator and SVF filters | OSC · FILTER · SPACE (glide, voice count / mono, noise, level) | ADSR | **MOTION**: vibrato, filter sweep and pulse morph |
| 3 | **FOLD** | West-coast "bongo" with 4 voices: FM sine into a wavefolder into a low pass gate | FOLDER (fold, symmetry, ratio, FM) · LPG · MORE (glide, drift, noise) | **CONTOUR**: attack, fold decay, fold env, cycling loop | **CHAOS**: LFO or sample-and-hold into fold and pitch |
| 4 | **STRING** | Karplus-Strong plucked strings with a bow, 4 voices | PLUCK (decay, brightness, pick position, body) · TONE | **BOW**: bow level, attack, release, color | **VIBRATO**: rate, depth, delay, tremolo |

**FX** is a shared tempo-synced ping-pong delay (1/32 to dotted 1/4) with a bit crusher.

## Buttons

| Button | Calmy Jane mode |
|--------|-----------------|
| HOME | Synth menu. White keys 1-4 pick a synth, and the knobs set tempo, swing, delay and crush. |
| EDIT / ENV / LFO / FX | Parameter pages. Press EDIT again for the next page. |
| SEQ | Sequencer. Press it again to cycle STEPS, GROOVE and GENERATE. |
| PLAY | Start or stop the sequencer. |
| REC | Record. When stopped, keys write a note and advance. When playing, keys record in time. |
| ARP | Generate a brand-new groove in the current scale. |
| GLO | Tap to mutate the pattern a little. Hold it and press white key 1-8 to switch pattern (queued to the bar). |
| SAVE | Copy the pattern to the next slot and switch there, for instant variations. |
| SCL | Toggle keys between PLAY (the keys play the synth) and TRANSPOSE (while running, a key transposes the pattern live). |
| OCT- / OCT+ | Keyboard octave. On SEQ they flip steps 1-16 and 17-32. |

## Sequencer

The 303-style sequencer has up to 32 steps per pattern, 8 patterns, and per-step note, accent, slide and tie.
It also has swing, gate length and a root shift.

- **White keys** toggle and select steps. Tap a selected active step again to turn it into a rest.
- **Black keys** edit on the fly: `ACC` `SLD` `TIE` `OCT-` `OCT+` `<<` `>>` `GEN` `MUT` `CLR` `X2`. The last ones
  shift the pattern, generate a new groove, mutate, clear, or double the length.
- **STEPS page** knobs: note of the selected step, length, swing, tempo. The SELECT encoder moves the cursor.
- **GROOVE page** knobs: gate %, root, pattern (queued), keys mode.
- **GENERATE page** knobs: density, accents, slides, scale (minor, phrygian, dorian, minor pentatonic, blues,
  major, harmonic minor, chromatic). Then press **ARP** or the `GEN` key.

External MIDI notes play the current synth while the mode is active, and MIDI Start and Stop control the sequencer.

Calmy Jane settings and patterns live in RAM. They survive leaving and re-entering the mode, but not a power cycle,
because the stock firmware already uses the whole user Flash partition.

## How it hooks in

All new code is in [app/calmyjane/](app/calmyjane). The stock firmware only changes in four places:

- [app/board/audio.c](app/board/audio.c): the audio interrupt renders `cj_render()` instead of the stock engine while the mode is active.
- [app/screen.c](app/screen.c): the panel loop calls `cj_panel_hook()`, which detects the gesture and takes over the panel. On return it forces a full stock repaint.
- [app/midi_router.c](app/midi_router.c): MIDI input goes to the mode while it is active.
- [web/engine/Simulator.c](web/engine/Simulator.c): the browser simulator uses the same audio switch.

The DSP is libm-free and has no doubles. Every audio-path function is placed in internal SRAM (`FM1_AUDIO_CODE`),
as the SDK requires for code that runs during Flash writes.

The greeting is generated with Windows speech synthesis by
[tools/calmyjane/make_sample.ps1](tools/calmyjane/make_sample.ps1). It is stored as 16 kHz µ-law, about 26 KB.

## Build and test

```powershell
# Browser simulator (WASI SDK 27)
$env:FM1_WASI_SDK = 'C:\path\to\wasi-sdk-27.0-x86_64-windows'
.\tools\Build-Web.ps1 -LocalPreview      # -> build/preview/index.html
node tools/calmyjane/simtest.mjs          # headless test: screenshots + WAVs in build/simtest

# Firmware (JieLi toolchain 2.5.3, see README.upstream.md)
.\sdk\Build.ps1 -FirmwareOnly -Toolchain 'C:\JL\pi32'   # -> build/dx7/generated/FM1_OFFICIAL_OPEN.fwsc
```

Flash the `.fwsc` with the FM1 workbench or another FM-1 updater over USB-MIDI. M-VAVE's own updater
(https://www.m-vave.com/download) always restores the original V15 firmware. **Flashing is at your own risk.**
Back up your projects, voices and samples first.

## License

GPLv3 with the FM1 SDK linking exception, the same as upstream. See [LICENSE.md](LICENSE.md) and [THIRD_PARTY.md](THIRD_PARTY.md).

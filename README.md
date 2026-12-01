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

## How it fits: a RAM overlay

M-VAVE's open firmware fills the FM-1's 1 MiB Flash almost exactly: the stock image leaves **345 bytes** free. The
closed engine library also hardcodes the user-Flash layout, so the partition can't be resized safely. CalmVave
therefore works in two parts:

1. **The firmware image** ([app/cj_host.c](app/cj_host.c)) is stock FM1 Open plus a tiny loader and four hooks:
   - the audio interrupt ([app/board/audio.c](app/board/audio.c)),
   - the panel loop ([app/screen.c](app/screen.c)),
   - MIDI routing ([app/midi_router.c](app/midi_router.c)),
   - the browser simulator ([web/engine/Simulator.c](web/engine/Simulator.c)).

   To make room, a few one-time board init functions are built for size instead of speed. The image is
   **64 bytes smaller than stock**.
2. **The Calmy Jane overlay** ([calmyjane/](calmyjane)) is linked on its own at the address of a 112 KiB RAM buffer in
   the firmware. It is stored in a reserved 64 KiB strip of the user Flash, `[450560, 516096)`, directly below the
   DX7 voice library.

When you hold the gesture, the loader copies the overlay into RAM, checks its CRC and hands it the panel, the audio
path and MIDI. Every call between the two parts goes through function pointers ([app/cj_host.h](app/cj_host.h)), so
link-time optimisation in the firmware can't break the calling convention. If no valid overlay is present, the
gesture does nothing and the FM-1 behaves exactly like stock.

The greeting stays in Flash. It is read through the same memory-mapped window the stock sampler streams from inside
its audio interrupt. The DSP is libm-free and has no doubles.

**Trade-off:** sample banks can use up to **380,928 bytes (~16.6 s)** instead of ~19.5 s. A larger bank written from the
workbench overwrites the overlay. The mode then simply stops opening until you reinstall it.

## Build

```powershell
# Firmware (JieLi toolchain 2.5.3 in C:\JL; see README.upstream.md)
.\sdk\Build.ps1 -FirmwareOnly -Toolchain 'C:\JL\pi32'   # -> build/dx7/generated/FM1_OFFICIAL_OPEN.fwsc
# Overlay, linked against that exact firmware build
.\tools\calmyjane\Build-Overlay.ps1                      # -> build/calmyjane/calmyjane.blob

# Browser simulator (WASI SDK 27) and headless test: screenshots + WAVs in build/simtest
$env:FM1_WASI_SDK = 'C:\path\to\wasi-sdk-27.0-x86_64-windows'
.\tools\Build-Web.ps1 -LocalPreview
node tools/calmyjane/simtest.mjs
```

The JieLi installer refuses to run without CodeBlocks. You can unpack it instead with
[innoextract](https://github.com/dscharrer/innoextract): `innoextract -d out 2.5.3.exe`, then move `out\C$\JL` to
`C:\JL`. The build checks the toolchain's hashes either way.

## Install on an FM-1

**Flashing is at your own risk.** Back up projects, DX7 voices and samples first. M-VAVE's updater
(https://www.m-vave.com/download) restores the original V15 firmware.

1. **Firmware:** run `.\tools\calmyjane\Flash-Firmware.ps1` after `.\sdk\Build.ps1 -Package`. No browser is
   needed. M-VAVE's own `sdk/WebUpdate.js` unpacks and verifies the package in Node, and
   [CalmVaveTool.cs](tools/calmyjane/CalmVaveTool.cs) runs the same device-driven transfer as the workbench over
   Windows MIDI. A stock V15 unit takes the workbench's migration route. If the flash is interrupted, run it again
   and it resumes from the update loader. You can also use the built workbench page
   (`build/official-web/FM1-Official-Open-Source.html`) in Chrome: *Device update*, then *Force flash* for V15.
2. **Overlay:** run `.\tools\calmyjane\Install-Overlay.ps1 -Port USB-Midi`. It backs up your sample bank to
   `build/calmyjane/backups`, writes the overlay, and puts the bank back, using only the stock sample-transfer
   commands. Close the workbench page first: Windows MIDI ports can only be open in one program at a time.
3. Hold **OCT-** and **OCT+** for one second.

Re-run step 2 after every firmware rebuild, because the overlay is linked against the exact firmware it runs with.

## License

GPLv3 with the FM1 SDK linking exception, the same as upstream. See [LICENSE.md](LICENSE.md) and [THIRD_PARTY.md](THIRD_PARTY.md).

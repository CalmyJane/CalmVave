# CalmVave: a hidden techno groovebox for the M-VAVE FM-1

CalmVave is a fork of M-VAVE's official open firmware, [m-vave/fm1_open](https://github.com/m-vave/fm1_open) (FM1 Open V14).
By default the FM-1 behaves exactly like FM1 Open, M-VAVE's 8-track instrument. A secret gesture switches it into
**Calmy Jane mode**: a spoken "Hello Calmy Jane!", then an 8-track techno groovebox.

> **Enter or leave:** hold **OCT-** and **OCT+** together for one second.

A one-page control map (German) is in [docs/calmyjane-map.html](docs/calmyjane-map.html).

The original upstream README is kept as [README.upstream.md](README.upstream.md).

## The groovebox

Hard techno first: kick, rumble and bass carry everything; hats, clap and percussion sit around them; one lead if any.

**Tracks** (each lane on the screen has its own colour):

| # | Track | Sound |
|---|-------|-------|
| 1 | KICK | Synthesized kick: pitch sweep, click, heavy drive |
| 2 | CLAP | Three-burst clap. It also turns into the snare roll for builds |
| 3 | HAT | Six-oscillator metallic closed hat. It chokes the open hat |
| 4 | OHAT | Open hat |
| 5 | PERC | FM percussion, pitched per step |
| 6 | RMBL | Rumble: a driven, double low-passed thump on the 16ths after the kick |
| 7 | BASS | The 303-style mono bass: rolling 16ths, offbeat or acid lines |
| 8 | LEAD | One hoover/supersaw lead: stabs, holds or an arp |

**Presets** (HOME): HARD RUMBLE, ACID HARD, ROLLING, INDUSTRIAL, SCHRANZ, HOOVER, DARK TUNNEL, BOUNCE (140-155 BPM).
Each one sets the tempo, the sounds, the generator style and its **four macro knobs**. Loading a preset writes an
8-pattern mini song: patterns 1-4 progress, 5 is a breakdown, 6 is a build with a snare roll, and 7-8 are the peak.

**Macros** on KNOB 1-4. They are speed-sensitive: a slow turn is fine-grained, and a fast spin sweeps the whole
range in about one turn. Each preset picks four of these:

| Macro | What it does |
|-------|--------------|
| BUILD | One-knob drop: high-pass, snare roll, faster roll, riser, then silence at the top. Let go for the drop |
| RUMBLE | More, longer, dirtier rumble |
| SQUELCH | Bass cutoff, resonance, envelope and distortion together |
| DRIVE | Master and kick distortion |
| FILTER | DJ filter: low-pass to the left, high-pass to the right |
| ROLL | Snare roll at 1/8, 1/16, 1/32 or 1/48 with rising pitch |
| CRUSH | Bit and rate crusher |
| THROW | Delay throw |
| DENSITY | Thins out or fills up hats and perc |
| KILL | Kick, rumble and bass kill |
| GATE | 16th-note gate on the lead |
| KICK | Kick pitch and punch |
| DECAY | Longer or shorter drums |
| SWING | Swing amount |

## Controls

| Control | Action |
|---------|--------|
| PLAY | Start or stop |
| Black keys 1-8 | Select a track (its lane is highlighted). The black keys flash when their track plays |
| White keys 1-16 | Toggle the steps of the selected track (lit means on, blinking shows the playhead) |
| Black key 9 / 10 / 11 | Accent mode / generate a new pattern for this track / clear the track |
| KNOB 1-4 | The preset's four macros |
| GLO (latching) or hold OCT- | **Mute mode**: white 1-8 mute tracks, white 9-16 pick pattern 1-8 (it switches on the next bar) |
| ARP | Tap for a variation. Hold for a brand-new groove |
| LFO | EVOLVE on or off: a variation every 8 bars, with a fill on bar 8 |
| ENV | Fill now |
| SAVE | Copy the pattern to the next slot and go there |
| EDIT | Track pages: STEP (note, length for polymeter, level, delay send), then SOUND / engine pages |
| FX | TEMPO, SWING, delay time and feedback. Press FX again for return, crush, root and scale |
| HOME | Preset list. White keys 1-8 load a preset |
| SEL (SCL) | KEYS mode: the keyboard plays the selected track live. OCT-/OCT+ change the octave |
| REC | Record from the keys into the selected track, quantized to the step |
| PRESETS encoder | Next or previous track (SELECT and ALGORITHM flip EDIT/FX pages) |

External MIDI notes play the selected melodic track (or BASS). MIDI Start and Stop run the sequencer.
Groovebox state lives in RAM. It survives leaving and re-entering the mode, but not a power cycle.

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
2. **The Calmy Jane overlay** ([calmyjane/](calmyjane)): 36 KiB of code plus a 13 KiB IMA-ADPCM greeting. It is linked on its own at the address of a 112 KiB RAM buffer in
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

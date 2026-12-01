# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Regenerate the "Hello Calmy Jane" greeting with Windows speech synthesis,
# then convert it into app/calmyjane/cj_hello.inc.
param([string]$Voice = 'Microsoft Zira Desktop', [string]$Text = 'Hello, Calmy Jane!')
$ErrorActionPreference = 'Stop'
$wav = Join-Path $PSScriptRoot 'hello_raw.wav'
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
try {
    $s.SelectVoice($Voice)
    $fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050,
        [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
    $s.SetOutputToWaveFile($wav, $fmt)
    $s.SpeakSsml("<speak version=`"1.0`" xmlns=`"http://www.w3.org/2001/10/synthesis`" xml:lang=`"en-US`"><prosody pitch=`"+20%`" rate=`"-5%`">$Text</prosody></speak>")
    $s.SetOutputToNull()
} finally { $s.Dispose() }
python (Join-Path $PSScriptRoot 'make_sample.py') $wav

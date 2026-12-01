# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Install the CalmVave overlay on a connected FM-1 running CalmVave firmware.
#   .\tools\calmyjane\Install-Overlay.ps1             # install build/calmyjane/calmyjane.blob
#   .\tools\calmyjane\Install-Overlay.ps1 -Identify   # just report what is connected
# Close the workbench page and other MIDI software first: Windows MIDI ports
# can only be opened by one program at a time.
param([switch]$Identify, [switch]$Stats, [int]$Seconds = 10, [string]$Blob, [string]$Port = 'USB-Midi')
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if (!('CalmVaveTool' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'CalmVaveTool.cs') }
if ($Identify) { [CalmVaveTool]::IdentifyDevice($Port); return }
if ($Stats) { [CalmVaveTool]::AudioStats($Port, $Seconds); return }
if (!$Blob) { $Blob = Join-Path $root 'build/calmyjane/calmyjane.blob' }
[CalmVaveTool]::Log = [Action[string]] { param($m) Write-Host $m }
[CalmVaveTool]::InstallOverlay($Port, (Resolve-Path $Blob).Path, (Join-Path $root 'build/calmyjane/backups'))

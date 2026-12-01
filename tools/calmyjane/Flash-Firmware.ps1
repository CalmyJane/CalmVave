# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Flash the CalmVave firmware to a USB-connected FM-1 without a browser.
# The package is unpacked by M-VAVE's own sdk/WebUpdate.js (run in Node by
# extract_update.mjs); CalmVaveTool.cs runs the same device-driven transfer
# loop as the workbench page. Stock V15 takes the workbench's force route.
# Interrupted? Run it again: it resumes from the update loader.
param([string]$Workbench)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if (!$Workbench) { $Workbench = Join-Path $root 'build/official-web/FM1-Official-Open-Source.html' }
$out = Join-Path $root 'build/calmyjane/update'
node (Join-Path $PSScriptRoot 'extract_update.mjs') $Workbench $out
if ($LASTEXITCODE -ne 0) { throw 'Package check failed' }
$info = Get-Content (Join-Path $out 'update.json') -Raw | ConvertFrom-Json
if (!('CalmVaveTool' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'CalmVaveTool.cs') }
[CalmVaveTool]::Log = [Action[string]] { param($m) Write-Host $m }
[CalmVaveTool]::FlashFirmware((Join-Path $out 'image.bin'), $info.product, $info.loaderIdentity, [int]$info.family, $info.build_id)

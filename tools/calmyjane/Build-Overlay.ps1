# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
# Build the CalmVave overlay against the firmware image in build/dx7.
# Run sdk/Build.ps1 first: the overlay is linked at that image's
# cj_overlay_ram address and must be rebuilt whenever the firmware changes.
param([string]$Toolchain = $(if ($env:FM1_PI32_TOOLCHAIN) { $env:FM1_PI32_TOOLCHAIN } else { 'C:\JL\pi32' }))
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$bin = Join-Path $Toolchain 'bin'
$elf = Join-Path $root 'build/dx7/sdk.elf'
$out = Join-Path $root 'build/calmyjane'
if (!(Test-Path -LiteralPath $elf)) { throw 'Build the firmware first: .\sdk\Build.ps1 -FirmwareOnly' }
[IO.Directory]::CreateDirectory($out) | Out-Null
function Run([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$([IO.Path]::GetFileName($exe)) failed ($LASTEXITCODE)" }
}
$symbols = & (Join-Path $bin 'llvm-nm.exe') $elf
$line = @($symbols | Where-Object { $_ -match '^([0-9a-fA-F]{8}) [bB] cj_overlay_ram$' })
if ($line.Count -ne 1) { throw 'cj_overlay_ram not found in the firmware image' }
$load = '0x' + $line[0].Substring(0, 8)
Write-Host "Overlay load address $load"

$flags = @('-target','pi32v2','-integrated-as','-mcpu=r3','-mfprev1','-Os','-DCJ_OVERLAY',
    '-Wall','-Wextra','-Werror','-Wno-unused-function','-Wframe-larger-than=2560',
    '-fno-common','-fallow-pointer-null','-fprefer-gnu-section','-femulated-tls','-Wno-shift-negative-value',
    '-fms-extensions','-fno-unwind-tables','-ffunction-sections','-fdata-sections','-fmessage-length=0',
    '-cl-single-precision-constant','-mllvm','-pi32v2-large-program=true','-D__GCC_PI32V2__')
foreach ($dir in @('sdk/include','sdk/include/libc','app/synth','sdk/config','app','calmyjane')) { $flags += '-I' + (Join-Path $root $dir) }
$objects = @()
foreach ($source in @('cj_overlay','cj_ui','cj_engines','cj_dsp')) {
    $object = Join-Path $out "$source.o"
    Write-Host "Compile calmyjane/$source.c"
    Run (Join-Path $bin 'clang.exe') ($flags + @('-c', (Join-Path $root "calmyjane/$source.c"), '-o', $object))
    $objects += $object
}
$overlayElf = Join-Path $out 'overlay.elf'
Run (Join-Path $bin 'pi32v2-ld.exe') (@('--plugin', (Join-Path $bin 'LLVMgold.dll'), '--gc-sections',
    "--defsym=CJ_LOAD=$load", '-T', (Join-Path $PSScriptRoot 'overlay.ld'), '-Map', (Join-Path $out 'overlay.map'),
    '-o', $overlayElf) + $objects + @('--start-group', (Join-Path $root 'sdk/lib/libc.a'),
    (Join-Path $root 'sdk/lib/libcompiler_rt.a'), '--end-group'))
$image = Join-Path $out 'overlay.bin'
Run (Join-Path $bin 'llvm-objcopy.exe') @('-O','binary','-j','.cj_image',$overlayElf,$image)
python -I (Join-Path $PSScriptRoot 'pack_overlay.py') $image $load (Join-Path $root 'calmyjane/cj_hello.inc') (Join-Path $out 'calmyjane.blob')
if ($LASTEXITCODE -ne 0) { throw 'Overlay packing failed' }

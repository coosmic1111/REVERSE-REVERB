# Ejecutar en PowerShell como administrador, con Ableton Live cerrado.
$ErrorActionPreference = "Stop"
$src = Join-Path (Split-Path $PSScriptRoot) "build\ReverseReverb_artefacts\Release\VST3\REVERSE REVERB.vst3"
$dst = Join-Path $env:CommonProgramFiles "VST3"
if (-not (Test-Path $src)) { throw "No existe $src. Ejecuta antes scripts\build.ps1" }
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item $src $dst -Recurse -Force
Write-Host "Instalado en $dst\REVERSE REVERB.vst3"

# Compila y prueba en Windows 11 (Visual Studio 2022 con "Desarrollo para el escritorio con C++").
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot)

function Invoke-Step { param([scriptblock]$Command) & $Command; if ($LASTEXITCODE -ne 0) { throw "Fallo: $Command" } }

Invoke-Step { cmake -S . -B build -G "Visual Studio 17 2022" -A x64 }
Invoke-Step { cmake --build build --config Release --parallel }
Invoke-Step { ctest --test-dir build -C Release --output-on-failure }
Write-Host "VST3: build\ReverseReverb_artefacts\Release\VST3\REVERSE REVERB.vst3"

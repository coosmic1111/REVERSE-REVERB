# REVERSE REVERB 1.0.0 — Independent Audio Tools

Plugin VST3 (C++17, JUCE 9.0.7, CMake) para Windows 11 x64 y Ableton Live.

## Obtener el VST3

### Opción A: GitHub compila por ti (sin instalar nada)
1. Crea un repositorio en GitHub y sube **el contenido** de esta carpeta, incluida `.github` (con GitHub Desktop es lo más fácil).
2. Pestaña **Actions** → "Compilar VST3 (Windows x64)" → **Run workflow** (también se lanza con cada push).
3. Al terminar en verde, descarga el artefacto `REVERSE-REVERB-Windows-x64`: contiene el `.vst3` y el instalador `.exe`.

Si sale en rojo, copia el mensaje de error del paso que falló.

### Opción B: compilar en tu PC
Dependencias: Visual Studio 2022 (carga "Desarrollo para el escritorio con C++", incluye Windows SDK), CMake 3.22+,
Git e internet (CMake descarga JUCE 9.0.7). Desde la carpeta del proyecto:

    powershell -ExecutionPolicy Bypass -File scripts\build.ps1

## Instalar
- Con el instalador: ejecuta `REVERSE-REVERB-1.0.0-Setup.exe` (no está firmado: Windows SmartScreen puede avisar).
- Manual: copia la carpeta `REVERSE REVERB.vst3` a `C:\Program Files\Common Files\VST3\`
  (o `scripts\install.ps1` como administrador).
- En Ableton: Preferencias → Plug-Ins → activa "Use VST3 Plug-In System Folders" → **Rescan**.
  Aparece en Plug-Ins → Independent Audio Tools.

## Licencia de JUCE
JUCE tiene licencia dual: AGPLv3 o comercial. Si vas a distribuir el plugin sin publicar el código,
revisa antes las condiciones en juce.com.

Manual de uso: `docs/MANUAL.md`. Estado de las pruebas: `docs/PRUEBAS.md`.

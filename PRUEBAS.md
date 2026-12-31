# Estado de las pruebas

## Verificado en Linux (GCC 13, JUCE 9.0.7), 30-12-2026
- Compilación del motor, el plugin VST3 (binario Linux) y la interfaz.
- `EngineTests`: 103/103 (22.05–96 kHz, mono/estéreo, alineación, MIX, WAV 24/32, AIFF, FLAC, presets).
- `PluginTests`: 18/18 (carga, preescucha, export, estado del proyecto, abrir/cerrar editor).
- Carga de MP3: comprobada aparte con un tono generado con ffmpeg.
- pluginval, nivel de exigencia 8: SUCCESS.

## NO verificado (requiere Windows)
- Compilación con Visual Studio 2022 y generación del `.vst3` de Windows.
- El instalador y el flujo de GitHub Actions.
- Carga en Ableton Live.
- **Arrastre nativo hacia Ableton** (implementado con la función de JUCE que usa OLE/CF_HDROP; sin probar).

## Lista para probar en Ableton
| # | Prueba | OK |
|---|--------|----|
| 1 | El plugin aparece tras Rescan y abre | |
| 2 | Arrastrar una muestra desde el Explorador | |
| 3 | ORIGINAL y RESULTADO suenan | |
| 4 | MIX cambia el sonido | |
| 5 | Arrastrar el resultado a una pista de audio | |
| 6 | EXPORT WAV y SHOW IN FOLDER | |
| 7 | Guardar el set, cerrar, reabrir: MIX, preset y muestra vuelven | |
| 8 | Cerrar y abrir la ventana varias veces, también mientras analiza | |

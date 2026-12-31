# Manual de REVERSE REVERB

## Flujo
1. Inserta el plugin en una pista de audio. La señal de la pista pasa sin cambios.
2. Arrastra un WAV, AIFF, FLAC o MP3 (máx. 120 s) a la ventana, o pulsa **LOAD SAMPLE**.
   Arrastra desde el Explorador de Windows. Para un clip que ya está en Live, localiza su archivo.
3. El análisis y la generación son automáticos.
4. Escucha con **ORIGINAL** y **RESULTADO** (la pista debe estar activa en el monitor de Live).
5. Ajusta **MIX**: 0 % solo original, 100 % solo reverse reverb.
6. Arrastra el texto **"Arrastra el resultado a tu DAW"** a una pista de audio.

## Alineación en la línea de tiempo
La reverb suena **antes** del sonido, así que el WAV empieza antes que la muestra original.
La gráfica indica "El original entra en X s": coloca el clip X segundos antes de donde estaba el original.
Con Warp desactivado en el clip se conserva el tiempo real.

## Exportación
- El WAV se crea solo en `Documentos\REVERSE REVERB\Renders`, con nombre `ReverseReverb_Processed_…`.
- **EXPORT WAV** guarda donde elijas; **SHOW IN FOLDER** muestra el archivo.
- En ⚙: 24 bits o 32-bit float, carpeta de renders y presets de usuario.
- No se normaliza. Solo si la mezcla superase -0.1 dBFS se reduce la ganancia para no saturar.
- Live puede referenciar el archivo arrastrado: usa "Collect All and Save" antes de mover o borrar renders.

## Presets
Default, Vocal, Ambient, Short, Long, Percussion y Cinematic Reverse. Cambian decaimiento, duración de la subida,
amortiguación, filtros, pre-delay, anchura, curva, fragmento de origen y nivel. El análisis los ajusta un poco
según la muestra (percusiva, brillante, grave o sostenida).

## Al reabrir un proyecto
Se guardan MIX, preset, ajustes y la **ruta** de la muestra (no el audio). Si mueves o borras la muestra,
vuelve a cargarla. Los clips ya arrastrados no se ven afectados.

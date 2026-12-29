# WM SILQ R Suppressor
Supresor dinámico de resonancias (VST3) para Windows y macOS, pensado para FL Studio. Algoritmo propio.

## Publicar y compilar
1. Ejecuta `publicar.bat` (Windows) o `sh publicar.sh` (macOS).
2. En GitHub, pestaña **Actions** > **Build VST3**: al terminar, descarga `WM-SILQ-Windows` o `WM-SILQ-macOS`.

## Instalar
- Windows: copia la carpeta `WM SILQ R Suppressor.vst3` a `C:\Program Files\Common Files\VST3\`
- macOS: cópiala a `/Library/Audio/Plug-Ins/VST3/` y, como no está notarizado, ejecuta
  `sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/WM SILQ R Suppressor.vst3"`
- FL Studio: Options > Manage plugins > Find installed plugins.

## Controles
- **Depth**: reducción máxima. **Sharpness**: qué tan estrechas son las resonancias atacadas.
- **Sensitivity**: cuánto debe sobresalir una resonancia para actuar (más = actúa antes).
- **Attack / Release**, **Mix**, **Delta** (escuchar solo lo eliminado), **ON/OFF**.
- **Nodos**: arrastra para enfocar o proteger zonas (más abajo = más reducción). Doble clic los pone a 0.
- **A/B**, presets y **Advanced** (Hard mode y Output).

Latencia: 2048 muestras a 44.1/48 kHz (FL Studio la compensa).

**Modo LIVE** (botón LIVE): 0 muestras de latencia añadida, para micrófono en vivo. Actívalo antes de empezar, no durante una toma. Usa ASIO con buffer de 128 y Depth de 3 a 6 dB. Es algo menos preciso, sobre todo en graves.

Usa JUCE (AGPLv3 o licencia comercial): revisa sus términos antes de distribuir o vender.

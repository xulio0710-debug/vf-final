# VFCS v1.0.0 by Prod Gebe  (estado: Milestone 02)

## Compilar en Windows
Requisitos: Visual Studio 2022 (Desarrollo para escritorio con C++), CMake 3.22+, Git.

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
    build\Release\VFCSTests.exe

Copia `build\VFCS_artefacts\Release\VST3\VFCS.vst3` a `C:\Program Files\Common Files\VST3\`
y en FL Studio usa Options > Manage plugins > Find installed plugins.

Sin Visual Studio: sube todo a un repositorio de GitHub (incluida la carpeta .github),
abre Actions y descarga el artefacto VFCS-VST3-Windows-x64.

## Uso
Dale play en FL (modo SONG): la voz se graba sola. Para, elige efectos, pinta y vuelve a dar play.
Ajustes: formato WAV, oversampling, tamano y borrar grabacion.
Los WAV quedan en Documentos/VFCS/Exports; no los borres si FL los esta usando.

## DSP
Orden: Stutter, Tape Stop, Distortion, Phone, Modulation, Reverb, Backverb. Solo se procesa lo pintado. Auto gain por efecto.

## Pendiente de verificar
Prueba en FL Studio (carga, automatizacion, arrastre) e instalador en Windows.

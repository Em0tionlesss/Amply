# AmpRig

Потрібно: CMake 3.22+, Git, компілятор C++17
(Windows: Visual Studio 2022 з "Desktop development with C++"; macOS: Xcode).

    cmake -B build
    cmake --build build --config Release

Перша конфігурація завантажує JUCE (потрібен інтернет).
Результат: `build/AmpRig_artefacts/Release/` (теки `VST3` і `Standalone`).

VST3 скопіюйте в `C:\Program Files\Common Files\VST3`
або `~/Library/Audio/Plug-Ins/VST3`.

Standalone: в Options > Audio/MIDI Settings зніміть "Mute audio input"
(спершу приберіть гучність, щоб не було фідбеку). Гітара має бути на вході 1.

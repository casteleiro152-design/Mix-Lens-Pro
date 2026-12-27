@echo off
echo === Configurando CyberLens Pro (VS 2022 x64) ===
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

echo === Compilando VST3 ===
cmake --build build --config Release --target CyberLensPro_VST3 --parallel
if errorlevel 1 exit /b 1

echo === Compilacion terminada ===
echo Tu plugin esta en: build\CyberLensPro_artefacts\Release\VST3\CyberLens Pro.vst3
pause

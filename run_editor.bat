@echo off
rem ============================================================
rem  AETHER ENGINE - Lancer l'editeur 3D
rem  Compile le moteur si necessaire, puis ouvre l'editeur.
rem ============================================================
cd /d "%~dp0"
set "CMAKE=cmake"
if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE=%ProgramFiles%\CMake\bin\cmake.exe"

if not exist "build\aether_viewport.exe" (
    if not exist "build\ALL_BUILD.vcxproj" (
        if exist build rd /s /q build
        echo Configuration CMake ^(generation des projets Visual Studio^)...
        for /f "delims=" %%i in ('python -c "import sys;print(sys.executable)"') do set "PYEXE=%%i"
for /f "delims=" %%i in ('python -c "import sys,os;print(os.path.dirname(sys.executable))"') do set "PYROOT=%%i"
        "%CMAKE%" -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="%PYEXE%" -DPython3_ROOT_DIR="%PYROOT%" || goto :fail
    )
    echo Compilation du moteur...
    "%CMAKE%" --build build --config Release || goto :fail
)

where python >nul 2>&1
if errorlevel 1 (
    echo [ERREUR] Python introuvable. Lancez install.bat d'abord.
    pause
    exit /b 1
)

python -c "import pygame" >nul 2>&1
if errorlevel 1 (
    echo Installation de pygame...
    python -m pip install pygame
)

echo Demarrage de l'editeur AETHER...
cd /d "%~dp0tools\editor"
python -m aether_editor
if errorlevel 1 (
    echo.
    echo [ERREUR] L'editeur s'est arretee avec une erreur ^(voir ci-dessus^).
    pause
)
exit /b 0

:fail
echo.
echo [ERREUR] Compilation impossible. Lancez install.bat pour installer
echo les prerequis, puis reessayez.
pause
exit /b 1

@echo off
rem ============================================================
rem  AETHER ENGINE - Creer le jeu executable (.exe)
rem  Compile le moteur puis exporte AETHER_DEMO en jeu autonome
rem  dans export\AETHER_DEMO_GAME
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
)
echo Compilation du moteur (Release)...
"%CMAKE%" --build build --config Release || goto :fail

if not exist "build\aether_cli.exe" goto :fail
if not exist "build\aether_viewport.exe" goto :fail

echo.
echo Validation du projet de demonstration...
build\aether_cli.exe validate demo\AETHER_DEMO

echo.
echo Export du jeu autonome...
build\aether_cli.exe package demo\AETHER_DEMO export\AETHER_DEMO_GAME
if errorlevel 1 goto :fail

echo.
echo === JEU EXPORTE ===
echo Le jeu est dans : export\AETHER_DEMO_GAME
echo   - Lanceur            : run_game.bat
echo   - Moteur du jeu      : bin\aether_viewport.exe
echo Le dossier exporte est autonome : copiez-le ou vous voulez
echo (aucun editeur requis, pygame et Python doivent rester installes).
echo.
choice /c ON /m "Lancer le jeu maintenant ? [O=oui / N=non]"
if errorlevel 2 goto :end
cd /d "%~dp0export\AETHER_DEMO_GAME"
call run_game.bat
:end
exit /b 0

:fail
echo.
echo [ERREUR] Export impossible. Lancez install.bat pour installer les
echo prerequis, puis reessayez.
pause
exit /b 1

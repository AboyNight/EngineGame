@echo off
rem ============================================================
rem  AETHER ENGINE - Installation des prerequis (Windows)
rem  Installe : Git, CMake, Visual Studio Build Tools (C++),
rem  Python 3 + pygame. Puis compile le moteur.
rem ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"

echo.
echo === AETHER ENGINE : installation des prerequis ===
echo.

where winget >nul 2>&1
if errorlevel 1 (
    echo [ERREUR] winget introuvable. Installez manuellement :
    echo   - Git      : https://git-scm.com/download/win
    echo   - CMake    : https://cmake.org/download/
    echo   - Python 3 : https://www.python.org/downloads/ ^(cochez "Add to PATH"^)
    echo   - VS Build Tools avec la charge "Developpement Desktop C++"
    pause
    exit /b 1
)

rem --- Git ---
where git >nul 2>&1
if errorlevel 1 (
    echo [1/6] Installation de Git...
    winget install --id Git.Git -e --accept-source-agreements --accept-package-agreements
) else (
    echo [1/6] Git deja installe.
)

rem --- CMake (version officielle de preference, pas une version MinGW) ---
if exist "%ProgramFiles%\CMake\bin\cmake.exe" (
    echo [2/6] CMake deja installe.
) else (
    echo [2/6] Installation de CMake...
    winget install --id Kitware.CMake -e --accept-source-agreements --accept-package-agreements
)

rem --- Python 3 ---
where python >nul 2>&1
if errorlevel 1 (
    echo [3/6] Installation de Python 3...
    winget install --id Python.Python.3.12 -e --accept-source-agreements --accept-package-agreements
) else (
    echo [3/6] Python deja installe.
)

rem --- Visual Studio Build Tools (compilateur C++) ---
where cl >nul 2>&1
if errorlevel 1 (
    if not exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools" (
        echo [4/6] Installation de Visual Studio Build Tools ^(peut prendre 10-30 min^)...
        winget install --id Microsoft.VisualStudio.2022.BuildTools -e ^
            --accept-source-agreements --accept-package-agreements ^
            --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
    ) else (
        echo [4/6] VS Build Tools deja installe.
    )
) else (
    echo [4/6] Compilateur MSVC deja disponible.
)

rem --- pygame (editeur et lecteur de jeu) ---
echo [5/6] Installation de pygame...
python -m pip install --upgrade pygame

rem --- Compilation du moteur ---
set "CMAKE=cmake"
if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE=%ProgramFiles%\CMake\bin\cmake.exe"
echo [6/6] Configuration et compilation du moteur...
if not exist "build\ALL_BUILD.vcxproj" (
    if exist build rd /s /q build
    echo Configuration CMake ^(generation des projets Visual Studio^)...
    for /f "delims=" %%i in ('python -c "import sys;print(sys.executable)"') do set "PYEXE=%%i"
for /f "delims=" %%i in ('python -c "import sys,os;print(os.path.dirname(sys.executable))"') do set "PYROOT=%%i"
    "%CMAKE%" -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="%PYEXE%" -DPython3_ROOT_DIR="%PYROOT%"
    if errorlevel 1 goto :fail
)
"%CMAKE%" --build build --config Release
if errorlevel 1 goto :fail

echo.
echo === INSTALLATION TERMINEE ===
echo - Editeur    : double-cliquez sur run_editor.bat
echo - Demo       : double-cliquez sur run_demo.bat
echo - Jeu .exe   : double-cliquez sur make_exe.bat
echo.
pause
exit /b 0

:fail
echo.
echo [ERREUR] Une etape a echoue. Verifiez les messages ci-dessus.
echo Conseil : fermez et rouvrez ce script apres l'installation de Python
echo pour que PATH soit mis a jour.
pause
exit /b 1

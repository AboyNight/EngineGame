@echo off
rem ============================================================
rem  AETHER ENGINE - Ouvrir le projet de demonstration AETHER_DEMO
rem ============================================================
cd /d "%~dp0"
if not exist "build\aether_viewport.exe" (
    echo Le moteur n est pas compile. Lancez install.bat d abord.
    pause
    exit /b 1
)
cd /d "%~dp0tools\editor"
python -m aether_editor --project "%~dp0demo\AETHER_DEMO"
if errorlevel 1 (
    echo.
    echo [ERREUR] L editeur s est arrete avec une erreur ^(voir ci-dessus^).
    pause
)

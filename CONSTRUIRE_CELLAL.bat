@echo off
title CELLAL 1.0.3 - compilation, tests et installation
cd /d "%~dp0"
echo CELLAL 1.0.3 - Made By Diagnostic Music (Khus)
echo Compilation 64 bits puis 32 bits, tests, installateur : 15 a 30 minutes...
powershell -NoProfile -ExecutionPolicy Bypass -Command "& { .\installer\build_windows.ps1 *>&1 | Tee-Object -FilePath build_log.txt; exit $LASTEXITCODE }"
if errorlevel 1 (
    echo.
    echo ECHEC de la compilation : voir build_log.txt
    echo ECHEC > build_status.txt
    pause
    exit /b 1
)
echo OK > build_status.txt
echo.
echo Compilation reussie. Installation (Windows va demander l'autorisation administrateur)...
call "%~dp0FINALISER_CELLAL.bat"

@echo off
title CELLAL 1.0.4 - installateur et installation
rem 1) cree dist\CELLAL-1.0.4-Windows-Setup.exe (Inno Setup)  2) installe CELLAL (VST3 32 + 64 bits)
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
cd /d "%~dp0"
set "LOG=%~dp0finaliser_log.txt"
echo CELLAL 1.0.4 - finalisation du %date% %time% > "%LOG%"
call :findiscc
if not defined ISCC (
    if exist "%~dp0..\_outils\innosetup-6.7.4.exe" (
        echo Installation de Inno Setup...
        start "" /wait "%~dp0..\_outils\innosetup-6.7.4.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS /SP-
        call :findiscc
    )
)
if not defined ISCC (
    echo ECHEC : Inno Setup introuvable >> "%LOG%"
    echo ECHEC : Inno Setup introuvable
    pause
    exit /b 1
)
echo ISCC : %ISCC% >> "%LOG%"
"%ISCC%" "%~dp0installer\cellal.iss" >> "%LOG%" 2>&1
set "SETUP=%~dp0dist\CELLAL-1.0.4-Windows-Setup.exe"
if not exist "%SETUP%" (
    echo ECHEC de la creation de l'installateur >> "%LOG%"
    echo ECHEC de la creation de l installateur - voir finaliser_log.txt
    pause
    exit /b 1
)
echo INSTALLATEUR CREE : %SETUP% >> "%LOG%"
echo Installation de CELLAL...
start "" /wait "%SETUP%" /SILENT /SUPPRESSMSGBOXES /NORESTART /NOCLOSEAPPLICATIONS /LANG=fr /LOG="%~dp0setup_log.txt"
echo Installation : code %errorlevel% >> "%LOG%"
dir "%CommonProgramFiles(x86)%\VST3\CELLAL.vst3" >> "%LOG%" 2>&1
dir "%CommonProgramW6432%\VST3\CELLAL.vst3" >> "%LOG%" 2>&1
echo FINALISATION TERMINEE >> "%LOG%"
echo.
echo ===============================================
echo   CELLAL 1.0.4 est installe.
echo   Cubase 5 : insert ^> EQ ^> CELLAL
echo ===============================================
echo.
pause
exit /b 0

:findiscc
set "ISCC="
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%LocalAppData%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
if exist "C:\Users\DIAGNOSTIC PROD\AppData\Local\Programs\Inno Setup 6\ISCC.exe" set "ISCC=C:\Users\DIAGNOSTIC PROD\AppData\Local\Programs\Inno Setup 6\ISCC.exe"
exit /b 0

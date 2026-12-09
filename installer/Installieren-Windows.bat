@echo off
REM AYZEE Tune - Installer fuer Windows (Rechtsklick - Als Administrator ausfuehren)
cd /d "%~dp0"
set DEST=%CommonProgramFiles%\VST3
if not exist "%DEST%" mkdir "%DEST%"
if exist "%DEST%\AYZEE Tune.vst3" rmdir /s /q "%DEST%\AYZEE Tune.vst3"
xcopy /e /i /y "AYZEE Tune.vst3" "%DEST%\AYZEE Tune.vst3" >nul
if errorlevel 1 (
  echo FEHLER: Bitte mit Rechtsklick "Als Administrator ausfuehren" starten.
) else (
  echo Fertig! AYZEE Tune ist installiert in %DEST%
  echo Starte deine DAW neu und lass sie nach neuen Plugins suchen.
)
pause

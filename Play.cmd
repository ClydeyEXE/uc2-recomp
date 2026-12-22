@echo off
rem Double-click to play what Setup.cmd built.
if not exist "%~dp0port\out\build\release\ucc2_recomp.exe" (
    echo The game is not built yet. Run Setup.cmd first.
    pause
    exit /b 1
)
set "PSModulePath="
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\play.ps1"

# Plays the game setup built, for Play.cmd. Settings are in the game: Options, Recomp Settings.
# The log is the newest game_*.log in port/out/build/release/logs.
$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "port\out\build\release\ucc2_recomp.exe"
Start-Process $exe -WorkingDirectory (Split-Path -Parent $exe)

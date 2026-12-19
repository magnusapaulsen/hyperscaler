@echo off
rem Hyperscaler - playtest launcher (runs the project directly from the editor build)
set UE=C:\Users\Magnus\Epic Games\UE_5.9
"%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0DatacenterTycoon.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash

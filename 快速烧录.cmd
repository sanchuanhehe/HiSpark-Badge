@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0firmware\badge-workshop\tools\quick_flash.ps1"
if errorlevel 1 (
    pause
    exit /b 1
)

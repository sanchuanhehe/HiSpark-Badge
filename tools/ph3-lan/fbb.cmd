@echo off
rem HiSpark PH3 user CLI
setlocal EnableExtensions DisableDelayedExpansion
for %%I in ("%~dp0..") do set "BASE=%%~fI\"
if not defined FBB_INSTALL_DIR set "FBB_INSTALL_DIR=%BASE%fbb"
set "CD="
if /I "%CD%"=="%BASE%badge-workshop" goto badge
goto run
:badge
if /I "%~1"=="--version" goto info
if /I "%~1"=="--help" goto info
call "%BASE%ph3-env.cmd" --prepare || exit /b 1
goto run
:info
call "%BASE%ph3-env.cmd" || exit /b 1
:run
"%BASE%fbb\venv\Scripts\fbb.exe" %*
exit /b %errorlevel%

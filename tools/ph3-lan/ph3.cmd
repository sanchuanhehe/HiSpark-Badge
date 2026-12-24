@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0badge-workshop" || exit /b 1
if /I "%~1"=="--shell" goto shell
call "%~dp0ph3-env.cmd" || goto done
if /I "%~1"=="--card" goto card
"%FBB_INSTALL_DIR%\venv\Scripts\python.exe" tools\setup_ph3.py %*
goto done
:card
uv run --python 3.12 workshop.py card
goto done
:shell
call "%~dp0ph3-env.cmd" --prepare || goto done
echo PH3 / WS53 - Native FBB CLI
echo   fbb build
echo   fbb run python tools\firmware.py --verify-only
echo   fbb run python tools\setup_ph3.py --flash COM5
echo   fbb monitor --port COM5 --baud 115200
powershell.exe -NoLogo -NoProfile -NoExit
:done
set "rc=%errorlevel%"
popd
exit /b %rc%

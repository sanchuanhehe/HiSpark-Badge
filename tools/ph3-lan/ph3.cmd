@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0badge-workshop" || exit /b 1
if /I "%~1"=="--shell" goto shell
call "%~dp0ph3-env.cmd" || goto done
if /I "%~1"=="--card" goto card
if "%~1"=="" goto build
"%FBB_INSTALL_DIR%\venv\Scripts\python.exe" tools\setup_ph3.py %*
goto done
:build
rem Match the CLI's short SDK path for Windows command-line limits.
python tools\setup_ph3.py --check || goto done
uv run --python 3.12 workshop.py card || goto done
call "%~dp0ph3-env.cmd" --prepare || goto done
"%FBB_INSTALL_DIR%\venv\Scripts\fbb.exe" build ws53_liteos_app -j8 || goto done
python tools\firmware.py --verify-only || goto done
"%BASE%hs-flash-PH3\Windows-x64\hsflash.exe" parse -f "output\ws53\fwpkg\pack_all_core\ws53_liteos_app\ws53_liteos_app_all_in_one.fwpkg"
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

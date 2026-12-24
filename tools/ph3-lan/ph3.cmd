@echo off
setlocal
set "BASE=%~dp0"
set "FBB_INSTALL_DIR=%BASE%fbb"
set "FBB_SDK_DIR=%BASE%fbb_ws53\src"
set "FBB_NO_UPDATE_CHECK=1"
set "FBB_ACTIVATED="
set "VIRTUAL_ENV="
set "PYTHONUTF8=1"
set "PYTHONHOME="
set "PYTHONPATH="
set "UV_OFFLINE=1"
set "UV_NO_INDEX=1"
set "UV_PYTHON_DOWNLOADS=never"
set "UV_CACHE_DIR=%BASE%uv-cache"
set "UV_FIND_LINKS=%BASE%wheels"
set "UV_PYTHON=%BASE%python\python.exe"
set "WS53_OPENSSL=%BASE%openssl-3.5.10\bin\openssl.exe"
set "OPENSSL_CONF=%BASE%openssl-3.5.10\openssl.cnf"
set "OPENSSL_MODULES="
set "PH3_GIT_CMD=__GIT_CMD__"
set "GIT_LFS_SKIP_SMUDGE="
set "PATH=%BASE%ws53-host-x86-v1\bin;%BASE%uv;%BASE%fbb\venv\Scripts;%PH3_GIT_CMD%;%BASE%openssl-3.5.10\bin;%BASE%python;%SystemRoot%\System32;%PATH%"
pushd "%BASE%badge-workshop" || exit /b 1
if /I "%~1"=="--shell" goto shell
if /I "%~1"=="--card" goto card
"%FBB_INSTALL_DIR%\venv\Scripts\python.exe" tools\setup_ph3.py %*
goto done
:card
uv run --python 3.12 workshop.py card
goto done
:shell
set "PH3_SDK="
for /f "delims=" %%I in ('python tools\firmware.py --prepare-only') do set "PH3_SDK=%%I"
if not defined PH3_SDK exit /b 1
if not exist "%PH3_SDK%\build.py" exit /b 1
set "FBB_SDK_DIR=%PH3_SDK%"
set "PH3_SDK="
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

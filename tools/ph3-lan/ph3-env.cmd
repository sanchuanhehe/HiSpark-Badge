set "BASE=%~dp0"
if not exist "%BASE%tmp\" mkdir "%BASE%tmp" || exit /b 1
set "TEMP=%BASE%tmp"
set "TMP=%TEMP%"
set "TMPDIR=%TEMP%"
set "FBB_INSTALL_DIR=%BASE%fbb"
set "FBB_SDK_DIR=%BASE%fbb_ws53\src"
set "FBB_NO_UPDATE_CHECK=1"
set "FBB_ACTIVATED="
set "VIRTUAL_ENV="
set "PYTHONUTF8=1"
set "PYTHONDONTWRITEBYTECODE=1"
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
set "PATH=%BASE%fbb\bin;%BASE%ws53-host-x86-v1\bin;%BASE%uv;%BASE%fbb\venv\Scripts;%PH3_GIT_CMD%;%BASE%openssl-3.5.10\bin;%BASE%python;%SystemRoot%\System32;%PATH%"
if /I not "%~1"=="--prepare" exit /b 0
set "PH3_SDK="
for /f "delims=" %%I in ('python tools\firmware.py --prepare-only') do set "PH3_SDK=%%I"
if not defined PH3_SDK exit /b 1
if not exist "%PH3_SDK%\build.py" exit /b 1
rem The Wi-Fi command repeats this final path component over 360 times.
set "FBB_SDK_DIR=%BASE%badge-workshop\build\sdk\s"
if not exist "%FBB_SDK_DIR%\" mklink /J "%FBB_SDK_DIR%" "%PH3_SDK%" >nul
python -B -c "import os,sys; sys.exit(0 if os.path.samefile(os.environ['FBB_SDK_DIR'],os.environ['PH3_SDK']) else 1)" || exit /b 1
set "PH3_SDK="
exit /b 0

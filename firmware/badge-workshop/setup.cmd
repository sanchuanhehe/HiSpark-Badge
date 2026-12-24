@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "PATH=%USERPROFILE%\.local\bin;%PATH%"
set "PYTHONUTF8=1"
set "FBB_NO_UPDATE_CHECK=1"
if "%~1"=="" goto build
if "%~1"=="--install-flasher" goto tools
if "%~1"=="--replace-fbb" goto build
set "UV_OFFLINE=1"
goto run
:build
where fbb.exe >nul 2>&1 || goto install
powershell.exe -NoProfile -Command "$v = fbb.exe --version; if ($v -match '(\d+\.\d+\.\d+)') { if ([version]$Matches[1] -ge [version]'1.3.0') { exit 0 } }; exit 1"
if errorlevel 1 goto install
:tools
where uv.exe >nul 2>&1 || goto install
goto run
:install
if "%UV_OFFLINE%"=="1" goto run
if "%~1"=="--install-flasher" goto uv_only
echo Installing uv, Python and FBB from HiSilicon...
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $env:FBB_SDK_DIR=$null; Set-Location $HOME; Invoke-RestMethod https://dl.hispark.hisilicon.com/bootstrap.ps1 | Invoke-Expression"
if errorlevel 1 echo Official setup incomplete. Checking local dependencies.
goto run
:uv_only
set "UV_INSTALL_DIR=%USERPROFILE%\.local\bin"
set "UV_NO_MODIFY_PATH=1"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; Invoke-RestMethod https://astral.sh/uv/install.ps1 | Invoke-Expression"
if errorlevel 1 goto failed
:run
where uv.exe >nul 2>&1 || (
    echo Missing uv. See guide section 2 and retry.
    goto failed
)
uv run --no-project --python 3.12 tools\setup_ph3.py %*
if errorlevel 1 goto failed
popd
if "%~1"=="" if not defined PH3_ONLINE pause
exit /b 0
:failed
popd
if "%~1"=="" if not defined PH3_ONLINE pause
exit /b 1

@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist leap.dll if exist "installs\leap.dll" cd installs
if not defined LEAPSDK_INSTALL_LOCATION set "LEAPSDK_INSTALL_LOCATION=%ProgramFiles%\Ultraleap\LeapSDK"
set "PATH=%LEAPSDK_INSTALL_LOCATION%\lib\x64;%PATH%"
if not exist leap.dll (
    echo Run demo.cmd from the CMake install folder containing leap.dll.
    goto failed
)
if not exist LeapC.dll if not exist "%LEAPSDK_INSTALL_LOCATION%\lib\x64\LeapC.dll" (
    echo Install the Ultraleap SDK or set LEAPSDK_INSTALL_LOCATION to its LeapSDK folder.
    goto failed
)
if not exist lua.exe (
    where lua.exe >nul 2>nul
    if errorlevel 1 (
        echo Lua 5.4 x64 is missing. Put lua.exe and lua54.dll alongside leap.dll.
        goto failed
    )
)
lua.exe -E examples\hands.lua "%~1"
if errorlevel 1 goto failed
popd
exit /b 0

:failed
popd
exit /b 1

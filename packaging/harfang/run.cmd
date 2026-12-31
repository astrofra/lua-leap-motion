@echo off
setlocal
pushd "%~dp0" || exit /b 1
echo HARFANG 3D  /  Hand tracking by Ultraleap
"bin\lua.exe" -E -e "package.path='./?.lua;./?/init.lua'; package.cpath='./bin/?.dll'" input_leap_motion.lua
set "result=%ERRORLEVEL%"
popd
if not "%result%"=="0" pause
exit /b %result%

@echo off
setlocal
cd /d "%~dp0ZeroM" || exit /b 1
call dev.cmd test journal || exit /b 1
call dev.cmd test mekanism || exit /b 1
call dev.cmd build || exit /b 1
call dev.cmd package workshop || exit /b 1
call dev.cmd package workshop --check || exit /b 1
echo Verified %CD%\Workshop-93-Tester.zip

@echo off
python "%~dp0tools\dev_build.py" %*
exit /b %errorlevel%

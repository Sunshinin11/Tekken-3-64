@echo off
title Tekken 3 64 - ROM Builder
cd /d "%~dp0"
if not exist "bin\builder.exe" goto zip
"bin\builder.exe" %*
exit /b
:zip
echo.
echo  Extract the whole ZIP to a folder before running this file.
echo.
pause

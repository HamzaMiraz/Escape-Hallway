@echo off
rem Builds EscapeHallway.exe on Windows with MinGW g++.
rem The exe is linked statically, so it runs on any Windows 10/11 PC
rem without installing anything. Usage: build.bat   (or: build.bat nopause)

setlocal
cd /d "%~dp0"

set "GXX="
rem 1) A portable compiler placed inside this folder (optional).
if exist "%~dp0tools\mingw64\bin\g++.exe" (
    set "GXX=%~dp0tools\mingw64\bin\g++.exe"
    set "PATH=%~dp0tools\mingw64\bin;%PATH%"
)
rem 2) Otherwise any g++ on the PATH.
if not defined GXX (
    where g++ >nul 2>nul && set "GXX=g++"
)
if not defined GXX (
    echo No C++ compiler found.
    echo Install MinGW-w64 g++ and add it to PATH, or unzip a portable MinGW
    echo ^(for example from https://winlibs.com^) into tools\mingw64 .
    goto :end
)

echo Building Escape Hallway with %GXX% ...
"%GXX%" -std=c++17 -Wall -Wextra -O2 -static -s src\*.cpp -o EscapeHallway.exe
if errorlevel 1 (
    echo.
    echo Build FAILED.
    goto :end
)
echo.
echo Build OK: EscapeHallway.exe  ^(double-click it to play^)

:end
if /i not "%~1"=="nopause" pause
endlocal

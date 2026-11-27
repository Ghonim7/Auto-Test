@echo off
REM ================================================================
REM  build.bat  —  Build "Auto Test.exe" (C++ / Qt6) and package it
REM  Needs: Visual Studio 2022 (C++ workload) + Qt 6.8 msvc2022_64
REM  Output: ..\Auto Test\  (copy this folder anywhere)
REM ================================================================
setlocal
set "HERE=%~dp0"
if "%QT_DIR%"=="" set "QT_DIR=C:\Qt\6.8.3\msvc2022_64"
set "VSDEVCMD=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" set "VSDEVCMD=C:\Program Files\Microsoft Visual Studio\2022\Professional\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" set "VSDEVCMD=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" ( echo Visual Studio 2022 not found. & exit /b 1 )
if not exist "%QT_DIR%\bin\windeployqt.exe" ( echo Qt not found at %QT_DIR% & exit /b 1 )

call "%VSDEVCMD%" -arch=x64 -host_arch=x64 >nul || exit /b 1

cmake -S "%HERE%." -B "%HERE%build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DIR%" || exit /b 1
cmake --build "%HERE%build" --config Release || exit /b 1

set "DIST=%HERE%..\Auto Test"
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%"
copy /y "%HERE%build\Auto Test.exe" "%DIST%\" >nul
copy /y "%HERE%..\data\injector_db.json" "%DIST%\" >nul
copy /y "%HERE%..\data\presets_common_rail.json" "%DIST%\" >nul
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw "%DIST%\Auto Test.exe" || exit /b 1

echo.
echo  DONE:  "%DIST%\Auto Test.exe"
endlocal

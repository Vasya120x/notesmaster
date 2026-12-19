@echo off
setlocal

set "BUILD_DIR=C:\Users\Public\nmcpp_release"
set "OUT_DIR=C:\Users\Public\NotesMaster_Release"

cmake -S "%~dp0." -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :error

cmake --build "%BUILD_DIR%" --target NotesMaster
if errorlevel 1 goto :error

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
copy /Y "%BUILD_DIR%\NotesMaster.exe" "%OUT_DIR%\NotesMaster.exe"
if errorlevel 1 goto :error

windeployqt --release --no-translations --no-opengl-sw "%OUT_DIR%\NotesMaster.exe"
if errorlevel 1 goto :error

for %%f in (libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll) do (
    if exist "C:\msys64\ucrt64\bin\%%f" copy /Y "C:\msys64\ucrt64\bin\%%f" "%OUT_DIR%\" >nul
)

robocopy "%OUT_DIR%" "%~dp0release" /E
if errorlevel 8 goto :error

for /f %%s in ('powershell -NoProfile -Command "[math]::Round((Get-ChildItem -Recurse '%~dp0release' | Measure-Object -Property Length -Sum).Sum / 1MB, 2)"') do set SIZE=%%s
echo.
echo Release folder size: %SIZE% MB
echo Done: %~dp0release\NotesMaster.exe
goto :eof

:error
echo Build or packaging failed with error code %errorlevel%.
exit /b 1
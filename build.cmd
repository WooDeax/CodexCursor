@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>nul
if errorlevel 1 (
  echo Open the x64 Native Tools Command Prompt for Visual Studio and run build.cmd.
  exit /b 1
)
if not exist build mkdir build
rc.exe /nologo /fo build\Cursor.res Cursor.rc || exit /b 1
cl.exe /nologo /EHsc /O2 /utf-8 /std:c++17 /Fo:build\Cursor.obj /Fe:build\CodexCursor.exe Cursor.cpp build\Cursor.res user32.lib shell32.lib ole32.lib uuid.lib oleaut32.lib advapi32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS || exit /b 1
echo Built build\CodexCursor.exe

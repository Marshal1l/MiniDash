@echo off
setlocal
cd /d "%~dp0"

call build.bat
if errorlevel 1 exit /b 1

set DIST=..\release\MiniDash_Windows_Portable
set ZIPOUT=..\release\MiniDash_Windows_Portable.zip
if not exist "%DIST%" mkdir "%DIST%"
if not exist "%DIST%\assets\game" mkdir "%DIST%\assets\game"

if exist "%DIST%\userdata" rmdir /S /Q "%DIST%\userdata"
mkdir "%DIST%\userdata\saves"
mkdir "%DIST%\userdata\ghosts"
mkdir "%DIST%\userdata\levels"
mkdir "%DIST%\userdata\ink_levels"
mkdir "%DIST%\userdata\fonts"
mkdir "%DIST%\userdata\music"

copy /Y "build\MiniDash.exe" "%DIST%\MiniDash.exe" >nul
if errorlevel 1 exit /b 1

robocopy "..\extracted\assets\game" "%DIST%\assets\game" /MIR /NFL /NDL /NJH /NJS /NP >nul
if %ERRORLEVEL% GEQ 8 (
  echo Asset mirror failed with exit code %ERRORLEVEL%
  exit /b 1
)

if not exist "%DIST%\assets\game\fonts" mkdir "%DIST%\assets\game\fonts"
robocopy "assets\fonts" "%DIST%\assets\game\fonts" /MIR /NFL /NDL /NJH /NJS /NP >nul
if %ERRORLEVEL% GEQ 8 (
  echo Font mirror failed with exit code %ERRORLEVEL%
  exit /b 1
)

if not exist "%DIST%\assets\game\backgrounds" mkdir "%DIST%\assets\game\backgrounds"
robocopy "assets\backgrounds" "%DIST%\assets\game\backgrounds" /MIR /NFL /NDL /NJH /NJS /NP >nul
if %ERRORLEVEL% GEQ 8 (
  echo Background mirror failed with exit code %ERRORLEVEL%
  exit /b 1
)

copy /Y "..\docs\portable_README.txt" "%DIST%\README.txt" >nul
if errorlevel 1 exit /b 1

if exist "%ZIPOUT%" del /F /Q "%ZIPOUT%"
powershell -NoProfile -Command "Add-Type -AssemblyName System.IO.Compression.FileSystem; [System.IO.Compression.ZipFile]::CreateFromDirectory((Resolve-Path '%DIST%').Path, (Join-Path (Resolve-Path '..\release').Path 'MiniDash_Windows_Portable.zip'), [System.IO.Compression.CompressionLevel]::Optimal, $true)"
if errorlevel 1 exit /b 1

echo Portable package ready: %DIST%
echo Portable archive ready: %ZIPOUT%

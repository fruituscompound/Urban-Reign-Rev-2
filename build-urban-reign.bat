@echo off
setlocal EnableExtensions EnableDelayedExpansion
title Urban Reign PC Port - Build ^& Create Shortcut

cd /d "%~dp0"
set "REPO_DIR=%CD%"
set "EXE_PATH=%REPO_DIR%\build\port\bin\urban.exe"
set "BIN_DIR=%REPO_DIR%\build\port\bin"

echo ========================================================
echo   Urban Reign PC Port - Recompile ^& Shortcut Builder
echo ========================================================
echo.

:: 1. Verify we are in the repo root
if not exist "%REPO_DIR%\build.py" (
    echo [ERROR] build.py not found in:
    echo         "%REPO_DIR%"
    echo.
    echo Place this .bat file in the root folder of the urban-reign fork
    echo ^(right next to build.py and CMakeLists.txt^) and run it again.
    goto :fail
)

:: 2. Find Python 3.10+
set "PY_CMD="
where py >nul 2>&1
if !errorlevel! equ 0 (
    py -3 -c "import sys; sys.exit(0 if sys.version_info >= (3,10) else 1)" >nul 2>&1
    if !errorlevel! equ 0 set "PY_CMD=py -3"
)
if not defined PY_CMD (
    where python >nul 2>&1
    if !errorlevel! equ 0 (
        python -c "import sys; sys.exit(0 if sys.version_info >= (3,10) else 1)" >nul 2>&1
        if !errorlevel! equ 0 set "PY_CMD=python"
    )
)
if not defined PY_CMD (
    echo [ERROR] Python 3.10 or newer was not found on PATH.
    echo Install Python 3.10+ from https://www.python.org/downloads/
    echo and check "Add python.exe to PATH".
    goto :fail
)
echo [OK] Python: %PY_CMD%

:: 3. Auto-detect Visual Studio (2026 / 2022 / Build Tools) if VSROOT is not already set
if not defined VSROOT (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq delims=" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do (
            if not defined VSROOT set "VSROOT=%%I"
        )
    )
)
if not defined VSROOT (
    for %%V in (18 2022) do (
        for %%E in (Community Professional Enterprise BuildTools) do (
            if not defined VSROOT (
                if exist "%ProgramFiles%\Microsoft Visual Studio\%%V\%%E\VC\Auxiliary\Build\vcvars64.bat" (
                    set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\%%V\%%E"
                )
            )
        )
    )
)
if not defined VSROOT (
    echo [ERROR] Visual Studio 2026/2022 with C++ Desktop Development was not found.
    echo Install Visual Studio Community ^(2026 or 2022^) with the
    echo "Desktop development with C++" workload ^(including CMake tools^),
    echo or set VSROOT to your Visual Studio installation folder.
    goto :fail
)
echo [OK] Visual Studio: "%VSROOT%"

:: 4. Make sure urban.exe is not currently running
tasklist /FI "IMAGENAME eq urban.exe" /NH 2>nul | find /I "urban.exe" >nul
if !errorlevel! equ 0 (
    echo.
    echo [ERROR] urban.exe is currently running.
    echo Close the game first so the linker can overwrite urban.exe.
    goto :fail
)

:: 5. Step 1: Generate C++ from the USA ISO if missing (or if --generate was passed)
set "FORCE_GEN=0"
if /I "%~1"=="--generate" set "FORCE_GEN=1"

if "!FORCE_GEN!"=="1" goto :do_generate
if not exist "%REPO_DIR%\generated\register_functions.cpp" goto :do_generate
echo [OK] Recompiled game code already exists in generated\ ^(skipping generate^).
goto :do_build

:do_generate
echo.
echo [1/3] Checking for Urban Reign ^(USA^) disc image...
set "FOUND_ISO="
if defined URBAN_ISO (
    if exist "%URBAN_ISO%" set "FOUND_ISO=%URBAN_ISO%"
)
if not defined FOUND_ISO (
    for %%F in ("%REPO_DIR%\game\*.iso") do (
        if not defined FOUND_ISO set "FOUND_ISO=%%~fF"
    )
)
if not defined FOUND_ISO (
    echo [ERROR] No .iso found in "%REPO_DIR%\game\".
    echo Copy your Urban Reign ^(USA, SLUS-21209^) .iso into the game\ folder
    echo ^(or set URBAN_ISO to its path^) and run this script again.
    goto :fail
)
echo [OK] Disc image: "!FOUND_ISO!"
echo.
echo [1/3] Generating C++ game code from ISO...
%PY_CMD% "%REPO_DIR%\build.py" generate
if !errorlevel! neq 0 (
    echo.
    echo [ERROR] Code generation failed ^(exit code !errorlevel!^).
    goto :fail
)

:do_build
echo.
echo [2/3] Compiling urban.exe ^(first build can take a while; incremental builds are fast^)...
%PY_CMD% "%REPO_DIR%\build.py" build
if !errorlevel! neq 0 (
    echo.
    echo [ERROR] Build failed ^(exit code !errorlevel!^).
    goto :fail
)

if not exist "%EXE_PATH%" (
    echo.
    echo [ERROR] Build finished, but "%EXE_PATH%" was not found.
    goto :fail
)
echo [OK] Built: "%EXE_PATH%"

:: 6. Step 3: Create Desktop and repo-root shortcuts (.lnk)
echo.
echo [3/3] Creating Windows shortcuts...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "$ws = New-Object -ComObject WScript.Shell; " ^
    "$desktop = [Environment]::GetFolderPath('Desktop'); " ^
    "$targets = @((Join-Path $desktop 'Urban Reign (Fork).lnk'), (Join-Path $env:REPO_DIR 'Urban Reign (Fork).lnk')); " ^
    "foreach ($lnkPath in $targets) { " ^
    "  $s = $ws.CreateShortcut($lnkPath); " ^
    "  $s.TargetPath = $env:EXE_PATH; " ^
    "  $s.WorkingDirectory = $env:BIN_DIR; " ^
    "  $s.IconLocation = $env:EXE_PATH + ',0'; " ^
    "  $s.Description = 'Urban Reign PC Port (Fork)'; " ^
    "  $s.Save(); " ^
    "  Write-Host ('[OK] Shortcut created: ' + $lnkPath); " ^
    "}"
if !errorlevel! neq 0 (
    echo [WARN] Could not create shortcut automatically, but urban.exe is ready at:
    echo        "%EXE_PATH%"
)

echo.
echo ========================================================
echo   Done! Double-click "Urban Reign (Fork)" on your
echo   Desktop ^(or in this folder^) to play.
echo ========================================================
echo.
choice /C YN /M "Launch Urban Reign now"
if !errorlevel! equ 1 (
    start "" /D "%BIN_DIR%" "%EXE_PATH%"
)
exit /b 0

:fail
echo.
echo Build did not complete. Press any key to close.
pause >nul
exit /b 1
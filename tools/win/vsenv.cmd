@echo off
if defined VSROOT if exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto found
for %%E in (Enterprise Professional Community BuildTools) do (
    if exist "C:\Program Files\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvars64.bat" (
        set "VSROOT=C:\Program Files\Microsoft Visual Studio\2022\%%E"
        goto found
    )
)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VSROOT=%%I"
    )
)
if not defined VSROOT goto novs
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto novs
:found
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
%*
exit /b %ERRORLEVEL%
:novs
echo Visual Studio 2022 not found. Set VSROOT to your Visual Studio installation directory.
exit /b 1

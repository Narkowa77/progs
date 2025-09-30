@echo off
setlocal enabledelayedexpansion

echo Cleaning previous build...
del NarkowaCash.exe 2>nul
del NarkowaCashSvc.exe 2>nul
del resources.o 2>nul
del resources.rc 2>nul
del app.manifest 2>nul

echo.
echo Generating manifest file...
(
    echo ^<?xml version="1.0" encoding="UTF-8" standalone="yes"?^>
    echo ^<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"^>
    echo   ^<assemblyIdentity version="1.0.0.0" processorArchitecture="*" name="NarkowaCash" type="win32"/^>
    echo   ^<description^>NarkowaCash Memory Cleaner^</description^>
    echo   ^<trustInfo xmlns="urn:schemas-microsoft-com:asm.v2"^>
    echo     ^<security^>
    echo       ^<requestedPrivileges^>
    echo         ^<requestedExecutionLevel level="requireAdministrator" uiAccess="false"/^>
    echo       ^</requestedPrivileges^>
    echo     ^</security^>
    echo   ^</trustInfo^>
    echo ^</assembly^>
) > app.manifest

echo.
echo Generating resource script...
(
    echo #include "resource.h"
    echo IDI_APPICON ICON "app_icon.ico"
    echo 1 RT_MANIFEST "app.manifest"
) > resources.rc

echo.
echo Compiling Service...
g++ -o NarkowaCashSvc.exe service/NarkowaCashSvc.cpp -static -lntdll
IF !ERRORLEVEL! EQU 0 (
    echo Service compiled successfully.
) ELSE (
    echo Service compilation FAILED!
    goto cleanup
)

echo.
echo Compiling resources...
windres -i resources.rc -o resources.o
IF !ERRORLEVEL! EQU 0 (
    echo Resources compiled successfully.
) ELSE (
    echo Resource compilation FAILED!
    goto cleanup
)

echo.
echo Compiling GUI...
g++ -o NarkowaCash.exe gui/NarkowaCashGUI.cpp gui/imgui/*.cpp resources.o -static -mwindows -ld3d11 -ldxgi -lpsapi -ld3dcompiler -lgdi32 -ldwmapi
IF !ERRORLEVEL! EQU 0 (
    echo GUI compiled successfully.
) ELSE (
    echo GUI compilation FAILED!
    goto cleanup
)

:cleanup
echo.
echo Cleaning up temporary files...
del resources.o 2>nul
del resources.rc 2>nul
del app.manifest 2>nul

echo.
echo Refreshing system icon cache...
taskkill /f /im explorer.exe >nul
timeout /t 1 /nobreak >nul
del /a /q "%localappdata%\Microsoft\Windows\Explorer\iconcache_*.db" >nul
start explorer.exe

echo.
echo Done!


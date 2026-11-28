@echo off
setlocal
cd /d "%~dp0"

echo ============================================================
echo  1. Killing Explorer (releases any lock on the old DLL)
echo ============================================================
taskkill /f /im explorer.exe
timeout /t 2 /nobreak >nul

echo.
echo ============================================================
echo  2. Removing old build artifacts
echo ============================================================
if exist watermark_hook.dll del /f /q watermark_hook.dll
if exist inject.exe        del /f /q inject.exe

echo.
echo ============================================================
echo  3. Building watermark_hook.dll
echo ============================================================
if not exist minhook\src\hook.c (
    echo ERROR: minhook\ folder not found next to this script.
    echo        git clone https://github.com/TsudaKageyu/minhook.git
    goto :restart_explorer_and_exit
)

gcc -shared watermark_hook.c minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c -Iminhook\include -o watermark_hook.dll -luser32
if errorlevel 1 (
    echo ERROR: watermark_hook.dll build failed.
    goto :restart_explorer_and_exit
)
echo OK: watermark_hook.dll built.

echo.
echo ============================================================
echo  4. Building inject.exe
echo ============================================================
gcc inject.c -o inject.exe -municode
if errorlevel 1 (
    echo ERROR: inject.exe build failed.
    goto :restart_explorer_and_exit
)
echo OK: inject.exe built.

echo.
echo ============================================================
echo  5. Restarting Explorer
echo ============================================================
start explorer.exe
timeout /t 2 /nobreak >nul

echo.
echo ============================================================
echo  6. Injecting
echo ============================================================
.\inject.exe "%~dp0watermark_hook.dll"

echo.
echo Done. Open DebugView (as admin, Capture Global Win32 ON),
echo refresh the desktop a few times, and look for [WM] lines.
goto :eof

:restart_explorer_and_exit
start explorer.exe
exit /b 1
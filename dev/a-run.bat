@echo off
rem ===================================================================
rem  SERVICES FOR Windows 1.2.0 - dev build script
rem  [1] compile all .cpp in dev\  -> main.exe
rem  [2] compile dev\trayhost\    -> trayhost.exe (system tray helper)
rem  [3] copy both exe to parent (Latest)
rem  -static -s: link libstdc++/libgcc INTO the exe and strip symbols.
rem  NOTE: keep this file ASCII-only; Chinese text in .bat breaks in cmd.
rem  Libs: wininet + advapi32 + winmm + iphlpapi + ws2_32 + psapi + gdi32 + zlib(-lz) + shell32
rem  -lz is required by mc\mc.cpp (natives unzip) and mc\mcdl.cpp (assets)
rem ===================================================================
cd /d "%~dp0"

echo [1/3] Compiling all cpp in dev ...
"D://MinGW//bin//g++.exe" -std=c++17 -Wall -O2 -static -s *.cpp mc\mc.cpp mc\mcdl.cpp mc\mods.cpp mc\auth.cpp mc\savebackup.cpp -o main.exe -finput-charset=UTF-8 -fexec-charset=UTF-8 -lwininet -ladvapi32 -lwinmm -liphlpapi -lws2_32 -lpsapi -lgdi32 -lz -lshell32
if errorlevel 1 (
    echo.
    echo Compile FAILED. See errors above.
    pause
    exit /b 1
)

echo [2/3] Compiling trayhost (icon resource + exe) ...
"D://MinGW//bin//windres.exe" trayhost\trayhost.rc -o trayhost\trayhost_res.o -I trayhost
if errorlevel 1 (
    echo.
    echo trayhost resource compile FAILED.
    pause
    exit /b 1
)
"D://MinGW//bin//g++.exe" -std=c++17 -Wall -O2 -static -s -mwindows trayhost\trayhost.cpp trayhost\trayhost_res.o -o trayhost\trayhost.exe -finput-charset=UTF-8 -fexec-charset=UTF-8
if errorlevel 1 (
    echo.
    echo trayhost compile FAILED.
    pause
    exit /b 1
)

echo [3/3] Copying exe files back to parent dir (Latest) ...
copy /Y "main.exe" "..\main.exe" >nul
copy /Y "trayhost\trayhost.exe" "..\trayhost.exe" >nul

echo.
echo Done. main.exe and trayhost.exe copied to Latest root.
pause

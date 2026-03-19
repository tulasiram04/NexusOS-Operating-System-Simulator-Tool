@echo off
setlocal enabledelayedexpansion
set "PATH=d:\4\w64devkit\bin;%PATH%"

echo [1/3] Compiling resource icon...
windres resource.rc -O coff -o resource.res

echo [2/3] Collecting source files...
set "SOURCES="
for /r %%f in (*.cpp) do (
    set "file_path=%%f"
    if "!file_path:\build\=!"=="!file_path!" (
        set "SOURCES=!SOURCES! "%%f""
    )
)

echo [3/3] Compiling NexusOS executable...
g++ -std=c++17 -O2 -Iinclude -pthread -mwindows -static -static-libgcc -static-libstdc++ -o NexusOS.exe !SOURCES! resource.res -lgdi32

if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Compilation failed!
    exit /b %ERRORLEVEL%
)

echo [3/3] Build completed successfully: NexusOS.exe

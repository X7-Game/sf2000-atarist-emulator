@echo off
setlocal enabledelayedexpansion

REM ========================================
REM Castaway GB300 FrogUI Build Script
REM For use with sf2000_multicore (Trademarked69)
REM Platform: GB300V2 (FROGGY_TYPE=GB300V2)
REM ========================================

for %%I in (.) do set FOLDER_NAME=%%~nxI

echo ========================================
echo Building %FOLDER_NAME% - Atari ST Emulator for GB300 FrogUI
echo Using Trademarked69/sf2000_multicore
echo ========================================

set MULTICORE_DIR=C:\Temp_FrogUI\sf2000_multicore
set CASTAWAY_DIR=%~dp0

REM Convert Windows path to WSL path
set DRIVE_LETTER=%CASTAWAY_DIR:~0,1%
for %%a in (a b c d e f g h i j k l m n o p q r s t u v w x y z) do call set DRIVE_LETTER=%%DRIVE_LETTER:%%a=%%a%%
set CASTAWAY_PATH_TAIL=%CASTAWAY_DIR:~2,-1%
set CASTAWAY_PATH_TAIL=%CASTAWAY_PATH_TAIL:\=/%
set WSL_CASTAWAY_PATH=/mnt/%DRIVE_LETTER%%CASTAWAY_PATH_TAIL%
set WSL_MULTICORE=/mnt/c/Temp_FrogUI/sf2000_multicore

echo WSL Path: %WSL_CASTAWAY_PATH%
echo Multicore: %MULTICORE_DIR%

echo.
echo [1/6] Cleaning previous build...
wsl -e bash -c "cd '%WSL_CASTAWAY_PATH%' && find . -name '*.o' -delete 2>/dev/null; rm -f castaway_libretro_sf2000.a core_87000000 2>/dev/null; true"

echo.
echo [2/6] Compiling Castaway library...
wsl -e bash -c "cd '%WSL_CASTAWAY_PATH%' && export PATH=/opt/mips32-mti-elf/2019.09-03-2/bin:/tmp/mips32-mti-elf/2019.09-03-2/bin:$PATH && make -f Makefile.libretro clean platform=sf2000 2>/dev/null; make -f Makefile.libretro platform=sf2000 -j4"

if %errorlevel% neq 0 (
    echo.
    echo *** COMPILATION FAILED ***
    pause
    exit /b 1
)

if not exist "%CASTAWAY_DIR%castaway_libretro_sf2000.a" (
    echo.
    echo *** ERROR: castaway_libretro_sf2000.a not created! ***
    pause
    exit /b 1
)

echo.
echo [3/6] Building multicore support files...
wsl -e bash -c "cd '%WSL_MULTICORE%' && export PATH=/opt/mips32-mti-elf/2019.09-03-2/bin:/tmp/mips32-mti-elf/2019.09-03-2/bin:$PATH && make -C libs/libretro-common 2>/dev/null || true"

echo.
echo [4/6] Copying multicore linker files (GB300V2)...
copy /Y "%MULTICORE_DIR%\linker_scripts\core.ld" "%CASTAWAY_DIR%" >nul
copy /Y "%MULTICORE_DIR%\linker_scripts\bisrv_GB300_V2-core.ld" "%CASTAWAY_DIR%" >nul
copy /Y "%MULTICORE_DIR%\libs\libretro-common\libretro-common.a" "%CASTAWAY_DIR%" >nul 2>nul

echo.
echo [5/6] Linking core_87000000 (GB300V2 FrogUI)...
wsl -e bash -c "cd '%WSL_CASTAWAY_PATH%' && chmod +x link_multicore.sh && ./link_multicore.sh GB300V2"

if %errorlevel% neq 0 (
    echo.
    echo *** LINKING FAILED ***
    pause
    exit /b 1
)

if not exist "%CASTAWAY_DIR%core_87000000" (
    echo.
    echo *** ERROR: core_87000000 not created! ***
    pause
    exit /b 1
)

echo.
echo [6/6] Renaming result...
move /Y "%CASTAWAY_DIR%core_87000000" "%CASTAWAY_DIR%core_87000000_gb300_frogui"

echo.
echo ========================================
echo BUILD SUCCESSFUL!
echo ========================================
echo.
echo Platform: GB300 V2 FrogUI (Trademarked69 multicore)
echo FROGGY_TYPE: GB300V2
echo.
echo Output: %CASTAWAY_DIR%core_87000000_gb300_frogui
for %%A in ("%CASTAWAY_DIR%core_87000000_gb300_frogui") do echo Size: %%~zA bytes
echo.
echo To deploy: copy core_87000000_gb300_frogui to SD:\cores\st\ (rename to core_87000000)
echo.
pause

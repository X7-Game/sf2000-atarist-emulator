@echo off
setlocal enabledelayedexpansion

for %%I in (.) do set FOLDER_NAME=%%~nxI

echo ========================================
echo Building %FOLDER_NAME% - Atari ST for SF2000
echo ========================================

set CORE_DIR=%~dp0
set DRIVE_LETTER=%CORE_DIR:~0,1%
for %%a in (a b c d e f g h i j k l m n o p q r s t u v w x y z) do call set DRIVE_LETTER=%%DRIVE_LETTER:%%a=%%a%%
set PATH_TAIL=%CORE_DIR:~2,-1%
set PATH_TAIL=%PATH_TAIL:\=/%
set WSL_PATH=/mnt/%DRIVE_LETTER%%PATH_TAIL%

echo.
echo [1/2] Compiling...
wsl -e bash -c "cd '%WSL_PATH%' && export PATH=/tmp/mips32-mti-elf/2019.09-03-2/bin:$PATH && make -f Makefile.libretro clean platform=sf2000 && make -f Makefile.libretro platform=sf2000 -j4"
if %errorlevel% neq 0 ( echo COMPILE FAILED & pause & exit /b 1 )

echo.
echo [2/2] Linking...
wsl -e bash -c "cd '%WSL_PATH%' && export PATH=/tmp/mips32-mti-elf/2019.09-03-2/bin:$PATH && mips-mti-elf-g++ -EL -march=mips32 -mtune=mips32 -msoft-float -Wl,--gc-sections --static -z max-page-size=32 -e __core_entry__ -T/mnt/c/Temp/sf2000_multicore_official/core.ld /mnt/c/Temp/sf2000_multicore_official/bisrv_08_03-core.ld -o core.elf -Wl,--start-group /mnt/c/Temp/sf2000_multicore_official/core_api.o /mnt/c/Temp/sf2000_multicore_official/lib.o /mnt/c/Temp/sf2000_multicore_official/video_sf2000.o /mnt/c/Temp/sf2000_multicore_official/debug.o castaway_libretro_sf2000.a /mnt/c/Temp/sf2000_multicore_official/libretro-common.a -lc -Wl,--end-group && mips-mti-elf-objcopy -O binary -R .MIPS.abiflags -R .note.gnu.build-id -R '.rel*' core.elf core_87000000"
if %errorlevel% neq 0 ( echo LINK FAILED & pause & exit /b 1 )

echo.
echo ========================================
echo BUILD OK!
echo ========================================
for %%A in ("%CORE_DIR%core_87000000") do echo Size: %%~zA bytes
pause
